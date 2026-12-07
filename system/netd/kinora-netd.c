#define _POSIX_C_SOURCE 200809L
#include "../common/kinora_sysfs.h"

#include <dirent.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

static volatile sig_atomic_t g_running = 1;

static void on_signal(int sig) {
    (void)sig;
    g_running = 0;
}

typedef struct {
    bool usb_gadget_present;
    char usb_iface[32];
    bool wifi_present;
    char wifi_iface[32];
    char wifi_state[32];
    bool bt_present;
} net_status_t;

static void ensure_dir(const char *dir) {
    struct stat st;
    if (stat(dir, &st) != 0) mkdir(dir, 0755);
}

static void probe_network(net_status_t *ns) {
    memset(ns, 0, sizeof(*ns));
    snprintf(ns->usb_iface, sizeof(ns->usb_iface), "none");
    snprintf(ns->wifi_iface, sizeof(ns->wifi_iface), "none");
    snprintf(ns->wifi_state, sizeof(ns->wifi_state), "UNAVAILABLE");

    char net_dir[256];
    if (kinora_join_path(net_dir, sizeof(net_dir), kinora_sysfs_root(), "sys/class/net") == 0) {
        DIR *d = opendir(net_dir);
        if (d) {
            struct dirent *de;
            while ((de = readdir(d)) != NULL) {
                if (de->d_name[0] == '.') continue;
                char oper_path[512], oper[32] = "unknown";
                if (snprintf(oper_path, sizeof(oper_path), "%s/%s/operstate", net_dir, de->d_name) < (int)sizeof(oper_path)) {
                    kinora_read_str(oper_path, oper, sizeof(oper));
                }

                char phy_path[512];
                struct stat st;
                bool is_wifi = (strncmp(de->d_name, "wlan", 4) == 0);
                if (!is_wifi &&
                    snprintf(phy_path, sizeof(phy_path), "%s/%s/phy80211", net_dir, de->d_name) < (int)sizeof(phy_path) &&
                    stat(phy_path, &st) == 0) {
                    is_wifi = true;
                }
                if (is_wifi) {
                    ns->wifi_present = true;
                    snprintf(ns->wifi_iface, sizeof(ns->wifi_iface), "%.31s", de->d_name);
                    snprintf(ns->wifi_state, sizeof(ns->wifi_state), "%.31s", oper);
                } else if (strncmp(de->d_name, "usb", 3) == 0 || strncmp(de->d_name, "rndis", 5) == 0) {
                    ns->usb_gadget_present = true;
                    snprintf(ns->usb_iface, sizeof(ns->usb_iface), "%.31s", de->d_name);
                }
            }
            closedir(d);
        }
    }

    char bt_dir[256];
    if (kinora_join_path(bt_dir, sizeof(bt_dir), kinora_sysfs_root(), "sys/class/bluetooth") == 0) {
        DIR *d = opendir(bt_dir);
        if (d) {
            struct dirent *de;
            while ((de = readdir(d)) != NULL) {
                if (de->d_name[0] != '.') {
                    ns->bt_present = true;
                    break;
                }
            }
            closedir(d);
        }
    }
}

static int format_net_status(const net_status_t *ns, char *buf, size_t sz) {
    return snprintf(
        buf, sz,
        "usb_gadget_present=%d\n"
        "usb_iface=%s\n"
        "wifi_present=%d\n"
        "wifi_iface=%s\n"
        "wifi_state=%s\n"
        "bt_present=%d\n"
        "cellular_modem=UNSUPPORTED\n",
        ns->usb_gadget_present ? 1 : 0,
        ns->usb_iface,
        ns->wifi_present ? 1 : 0,
        ns->wifi_iface,
        ns->wifi_state,
        ns->bt_present ? 1 : 0);
}

static void write_net_state(const net_status_t *ns) {
    const char *rdir = kinora_run_dir();
    ensure_dir(rdir);
    char tmp_path[256], final_path[256], payload[512];
    snprintf(tmp_path, sizeof(tmp_path), "%s/net.state.tmp", rdir);
    snprintf(final_path, sizeof(final_path), "%s/net.state", rdir);
    format_net_status(ns, payload, sizeof(payload));
    FILE *f = fopen(tmp_path, "w");
    if (!f) return;
    fputs(payload, f);
    fclose(f);
    rename(tmp_path, final_path);
}

static int open_socket(void) {
    const char *rdir = kinora_run_dir();
    ensure_dir(rdir);
    char sock_path[108];
    snprintf(sock_path, sizeof(sock_path), "%s/netd.sock", rdir);
    unlink(sock_path);
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", sock_path);
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(fd, 4) != 0) {
        close(fd);
        return -1;
    }
    chmod(sock_path, 0660);
    return fd;
}

int main(int argc, char **argv) {
    bool once = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--once") == 0) once = true;
        else if (strcmp(argv[i], "--help") == 0) {
            printf("Usage: kinora-netd [--once | --daemon]\n");
            return 0;
        }
    }

    net_status_t ns;
    probe_network(&ns);
    write_net_state(&ns);

    if (once) {
        char out[512];
        format_net_status(&ns, out, sizeof(out));
        fputs(out, stdout);
        return 0;
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    int sfd = open_socket();
    if (sfd < 0) {
        fprintf(stderr, "[kinora-netd] failed to bind socket (%s)\n", strerror(errno));
        return 1;
    }

    while (g_running) {
        struct pollfd pfd = { .fd = sfd, .events = POLLIN };
        int rc = poll(&pfd, 1, 5000);
        probe_network(&ns);
        write_net_state(&ns);
        if (rc > 0 && (pfd.revents & POLLIN)) {
            int cfd = accept(sfd, NULL, NULL);
            if (cfd >= 0) {
                char req[64], resp[512];
                ssize_t n = read(cfd, req, sizeof(req) - 1);
                if (n > 0) {
                    req[n] = '\0';
                    while (n > 0 && (req[n - 1] == '\n' || req[n - 1] == '\r')) req[--n] = '\0';
                    if (strcmp(req, "PING") == 0) snprintf(resp, sizeof(resp), "PONG\n");
                    else if (strcmp(req, "STATUS") == 0) format_net_status(&ns, resp, sizeof(resp));
                    else snprintf(resp, sizeof(resp), "ERR unknown_command\n");
                    if (write(cfd, resp, strlen(resp)) < 0) { /* ignore disconnect */ }
                }
                close(cfd);
            }
        }
    }

    close(sfd);
    {
        char sock_path[108];
        snprintf(sock_path, sizeof(sock_path), "%s/netd.sock", kinora_run_dir());
        unlink(sock_path);
    }
    return 0;
}
