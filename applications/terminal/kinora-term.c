#define _XOPEN_SOURCE 600
#define _POSIX_C_SOURCE 200809L
#include "../common/kinora_apps.h"

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define TERM_LINES 22
#define TERM_COLS  60

static int g_pty_master = -1;
static pid_t g_child_pid = -1;
static char g_lines[TERM_LINES][TERM_COLS + 1];
static int g_cur_line = 0;
static int g_cur_col = 0;

static void term_scroll(void) {
    for (int i = 0; i < TERM_LINES - 1; i++) {
        memcpy(g_lines[i], g_lines[i + 1], TERM_COLS + 1);
    }
    memset(g_lines[TERM_LINES - 1], 0, TERM_COLS + 1);
    g_cur_line = TERM_LINES - 1;
}

static void term_putc(char c) {
    if (c == '\r') {
        g_cur_col = 0;
        return;
    }
    if (c == '\n') {
        g_cur_col = 0;
        if (g_cur_line < TERM_LINES - 1) g_cur_line++;
        else term_scroll();
        return;
    }
    if (c == '\b' || c == 0x7f) {
        if (g_cur_col > 0) g_lines[g_cur_line][--g_cur_col] = '\0';
        return;
    }
    if ((unsigned char)c < 0x20) return;
    if (g_cur_col >= TERM_COLS) {
        term_putc('\n');
    }
    g_lines[g_cur_line][g_cur_col++] = c;
    g_lines[g_cur_line][g_cur_col] = '\0';
}

static void term_pump_pty(void) {
    if (g_pty_master < 0) return;
    char buf[256];
    ssize_t n;
    while ((n = read(g_pty_master, buf, sizeof(buf))) > 0) {
        for (ssize_t i = 0; i < n; i++) {
            term_putc(buf[i]);
        }
    }
}

static void sleep_ms(long ms) {
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static void write_pty_str(const char *s, size_t len) {
    if (g_pty_master < 0 || !s || len == 0) return;
    if (write(g_pty_master, s, len) < 0) {
        /* ignore closed pty */
    }
}

void kinora_app_terminal_init(void) {
    if (g_pty_master >= 0) return;
    memset(g_lines, 0, sizeof(g_lines));
    g_cur_line = 0;
    g_cur_col = 0;

    int master = posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (master < 0 || grantpt(master) != 0 || unlockpt(master) != 0) {
        if (master >= 0) close(master);
        snprintf(g_lines[0], TERM_COLS + 1, "PTY unavailable; offline shell mode.");
        return;
    }

    char *slave_name = ptsname(master);
    if (!slave_name) {
        close(master);
        return;
    }

    pid_t pid = fork();
    if (pid == 0) {
        setsid();
        int slave = open(slave_name, O_RDWR);
        if (slave >= 0) {
            dup2(slave, STDIN_FILENO);
            dup2(slave, STDOUT_FILENO);
            dup2(slave, STDERR_FILENO);
            if (slave > 2) close(slave);
        }
        close(master);
        setenv("TERM", "dumb", 1);
        execl("/bin/sh", "sh", (char *)NULL);
        _exit(127);
    }

    g_pty_master = master;
    g_child_pid = pid;
    const char *banner = "echo 'Kinora-OS Terminal (SM-J200G)'\n";
    write_pty_str(banner, strlen(banner));
    sleep_ms(30);
    term_pump_pty();
}

void kinora_app_terminal_shutdown(void) {
    if (g_pty_master >= 0) {
        close(g_pty_master);
        g_pty_master = -1;
    }
    if (g_child_pid > 0) {
        kill(g_child_pid, SIGTERM);
        waitpid(g_child_pid, NULL, WNOHANG);
        g_child_pid = -1;
    }
}

void kinora_app_terminal_draw(kinora_surface_t *s, bool osk_visible) {
    term_pump_pty();
    int area_h = osk_visible ? (622 - 114) : (s->height - 144 - 16);
    kinora_fill_rect(s, (kinora_rect_t){0, 114, s->width, area_h}, KINORA_COL_BLACK);

    /* Extra mobile terminal keys row */
    kinora_draw_button(s, (kinora_rect_t){16, 122, 92, 38}, "ls", false, false);
    kinora_draw_button(s, (kinora_rect_t){116, 122, 108, 38}, "uname", false, false);
    kinora_draw_button(s, (kinora_rect_t){232, 122, 108, 38}, "Ctrl-C", false, false);
    kinora_draw_button(s, (kinora_rect_t){348, 122, 84, 38}, "Tab", false, false);
    kinora_draw_button(s, (kinora_rect_t){440, 122, 84, 38}, "Clr", false, false);

    int term_h = osk_visible ? 438 : (s->height - 216);
    kinora_fill_rounded_rect(s, (kinora_rect_t){14, 170, 512, term_h}, 10,
                             KINORA_COL_SURFACE, KINORA_COL_BORDER);

    int max_vis = (term_h - 20) / 18;
    if (max_vis > TERM_LINES) max_vis = TERM_LINES;
    for (int i = 0; i < max_vis; i++) {
        kinora_draw_text_clipped(s, (kinora_rect_t){22, 180 + i * 18, 496, 16},
                                 24, 182 + i * 18, g_lines[i], KINORA_COL_TEXT, 1);
    }
}

void kinora_app_terminal_key(char ch) {
    if (g_pty_master < 0) return;
    write_pty_str(&ch, 1);
    sleep_ms(10);
    term_pump_pty();
}

bool kinora_app_terminal_touch(int x, int y, bool osk_visible) {
    (void)osk_visible;
    if (kinora_rect_contains((kinora_rect_t){16, 122, 92, 38}, x, y)) {
        write_pty_str("ls\n", 3);
        sleep_ms(20);
        term_pump_pty();
        return true;
    }
    if (kinora_rect_contains((kinora_rect_t){116, 122, 108, 38}, x, y)) {
        write_pty_str("uname -a\n", 9);
        sleep_ms(20);
        term_pump_pty();
        return true;
    }
    if (kinora_rect_contains((kinora_rect_t){232, 122, 108, 38}, x, y)) {
        kinora_app_terminal_key(0x03);
        return true;
    }
    if (kinora_rect_contains((kinora_rect_t){348, 122, 84, 38}, x, y)) {
        kinora_app_terminal_key('\t');
        return true;
    }
    if (kinora_rect_contains((kinora_rect_t){440, 122, 84, 38}, x, y)) {
        memset(g_lines, 0, sizeof(g_lines));
        g_cur_line = 0;
        g_cur_col = 0;
        return true;
    }
    return false;
}
