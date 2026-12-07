#define _POSIX_C_SOURCE 200809L
#include "../common/kinora_sysfs.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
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
    kinora_cpu_profile_t profile;
    bool screen_on;
    int saved_brightness_pct;
} powerd_state_t;

static void ensure_dir(const char *dir) {
    struct stat st;
    if (stat(dir, &st) != 0) {
        mkdir(dir, 0755);
    }
}

static int format_status(const powerd_state_t *st, const kinora_battery_t *bat,
                         const kinora_backlight_t *bl, char *buf, size_t sz) {
    const char *safety = "UNVERIFIED_TELEMETRY";
    if (bat->telemetry_valid) {
        safety = bat->thermal_warning ? "THERMAL_WARNING" : "OK";
    }
    return snprintf(
        buf, sz,
        "safety=%s\n"
        "battery_present=%d\n"
        "battery_supply=%s\n"
        "battery_status=%s\n"
        "battery_pct=%d\n"
        "battery_mv=%lld\n"
        "battery_temp_deci_c=%d\n"
        "backlight_available=%d\n"
        "backlight_pct=%d\n"
        "screen_on=%d\n"
        "profile=%s\n",
        safety,
        bat->available ? 1 : 0,
        bat->available ? bat->supply_name : "none",
        bat->status,
        bat->capacity_pct,
        (long long)(bat->voltage_uv / 1000),
        bat->temp_deci_c,
        bl->available ? 1 : 0,
        bl->available ? bl->percent : -1,
        st->screen_on ? 1 : 0,
        kinora_profile_name(st->profile));
}

static void write_state_file(const powerd_state_t *st, const kinora_battery_t *bat,
                             const kinora_backlight_t *bl) {
    const char *rdir = kinora_run_dir();
    ensure_dir(rdir);
    char tmp_path[256], final_path[256], payload[1024];
    snprintf(tmp_path, sizeof(tmp_path), "%s/power.state.tmp", rdir);
    snprintf(final_path, sizeof(final_path), "%s/power.state", rdir);
    format_status(st, bat, bl, payload, sizeof(payload));

    FILE *f = fopen(tmp_path, "w");
    if (!f) return;
    fputs(payload, f);
    fclose(f);
    rename(tmp_path, final_path);
}

static int open_control_socket(void) {
    const char *rdir = kinora_run_dir();
    ensure_dir(rdir);
    char sock_path[108];
    snprintf(sock_path, sizeof(sock_path), "%s/powerd.sock", rdir);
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

static void handle_client(int cfd, powerd_state_t *st) {
    char req[128];
    ssize_t n = read(cfd, req, sizeof(req) - 1);
    if (n <= 0) return;
    req[n] = '\0';
    while (n > 0 && (req[n - 1] == '\n' || req[n - 1] == '\r')) req[--n] = '\0';

    char resp[1024];
    kinora_battery_t bat;
    kinora_backlight_t bl;
    kinora_read_battery(&bat);
    kinora_read_backlight(&bl);

    if (strcmp(req, "PING") == 0) {
        snprintf(resp, sizeof(resp), "PONG\n");
    } else if (strcmp(req, "STATUS") == 0) {
        format_status(st, &bat, &bl, resp, sizeof(resp));
    } else if (strncmp(req, "SET_BRIGHTNESS ", 15) == 0) {
        int pct = atoi(req + 15);
        if (pct < 0) pct = 0;
        if (pct > 100) pct = 100;
        st->saved_brightness_pct = pct;
        if (kinora_set_backlight_pct(pct) == 0) {
            snprintf(resp, sizeof(resp), "OK brightness=%d\n", pct);
        } else {
            snprintf(resp, sizeof(resp), "ERR backlight_unavailable\n");
        }
    } else if (strncmp(req, "SET_PROFILE ", 12) == 0) {
        const char *p = req + 12;
        if (strcmp(p, "powersave") == 0) st->profile = KINORA_PROFILE_POWERSAVE;
        else if (strcmp(p, "performance") == 0) {
            /* Safety gate: refuse performance boost when battery telemetry is unverified */
            st->profile = bat.telemetry_valid ? KINORA_PROFILE_PERFORMANCE : KINORA_PROFILE_BALANCED;
        } else {
            st->profile = KINORA_PROFILE_BALANCED;
        }
        kinora_apply_cpu_profile(st->profile, bat.low_battery || bat.thermal_warning || !bat.telemetry_valid);
        snprintf(resp, sizeof(resp), "OK profile=%s\n", kinora_profile_name(st->profile));
    } else if (strcmp(req, "SCREEN_OFF") == 0) {
        st->screen_on = false;
        kinora_set_backlight_pct(0);
        snprintf(resp, sizeof(resp), "OK screen_on=0\n");
    } else if (strcmp(req, "SCREEN_ON") == 0) {
        st->screen_on = true;
        kinora_set_backlight_pct(st->saved_brightness_pct > 0 ? st->saved_brightness_pct : 60);
        snprintf(resp, sizeof(resp), "OK screen_on=1\n");
    } else {
        snprintf(resp, sizeof(resp), "ERR unknown_command\n");
    }

    if (write(cfd, resp, strlen(resp)) < 0) {
        /* ignore client disconnect */
    }
}

int main(int argc, char **argv) {
    bool once = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--once") == 0) once = true;
        else if (strcmp(argv[i], "--help") == 0) {
            printf("Usage: kinora-powerd [--once | --daemon]\n");
            return 0;
        }
    }

    powerd_state_t st = {
        .profile = KINORA_PROFILE_BALANCED,
        .screen_on = true,
        .saved_brightness_pct = 65
    };

    kinora_battery_t bat;
    kinora_backlight_t bl;
    kinora_read_battery(&bat);
    kinora_read_backlight(&bl);
    if (bl.available) st.saved_brightness_pct = bl.percent;

    /* Enforce safe profile automatically if telemetry is unverified or battery hot/low */
    kinora_apply_cpu_profile(st.profile, bat.low_battery || bat.thermal_warning || !bat.telemetry_valid);
    write_state_file(&st, &bat, &bl);

    if (once) {
        char out[1024];
        format_status(&st, &bat, &bl, out, sizeof(out));
        fputs(out, stdout);
        return 0;
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    int sfd = open_control_socket();
    if (sfd < 0) {
        fprintf(stderr, "[kinora-powerd] failed to bind control socket (%s)\n", strerror(errno));
        return 1;
    }

    while (g_running) {
        struct pollfd pfd = { .fd = sfd, .events = POLLIN };
        int rc = poll(&pfd, 1, 5000);
        if (rc > 0 && (pfd.revents & POLLIN)) {
            int cfd = accept(sfd, NULL, NULL);
            if (cfd >= 0) {
                handle_client(cfd, &st);
                close(cfd);
            }
        }
        kinora_read_battery(&bat);
        kinora_read_backlight(&bl);
        if (bat.thermal_warning || bat.low_battery) {
            kinora_apply_cpu_profile(st.profile, true);
        }
        write_state_file(&st, &bat, &bl);
    }

    close(sfd);
    {
        char sock_path[108];
        snprintf(sock_path, sizeof(sock_path), "%s/powerd.sock", kinora_run_dir());
        unlink(sock_path);
    }
    return 0;
}
