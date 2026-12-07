#define _POSIX_C_SOURCE 200809L
#include "../applications/common/kinora_apps.h"
#include "../system/common/kinora_sysfs.h"
#include "../ui/libkinora-ui/include/kinora_ui.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t g_running = 1;

static void on_signal(int sig) {
    (void)sig;
    g_running = 0;
}

typedef struct {
    kinora_app_id_t active_app;
    bool shade_open;
    bool power_menu_open;
    bool switcher_open;
    kinora_shell_prefs_t prefs;
    kinora_rect_t back_btn_rect;
    kinora_backend_kind_t bkind;
} shell_state_t;

typedef struct {
    const char *name;
    const char *tag;
    kinora_app_id_t app_id;
    bool is_action_shade;
    bool is_action_power;
} launcher_tile_t;

static const launcher_tile_t g_home_tiles[8] = {
    {"Settings", "CFG",  KINORA_APP_SETTINGS, false, false},
    {"Files",    "DIR",  KINORA_APP_FILES,    false, false},
    {"Terminal", "SH",   KINORA_APP_TERMINAL, false, false},
    {"SysInfo",  "CPU",  KINORA_APP_SYSINFO,  false, false},
    {"Editor",   "TXT",  KINORA_APP_EDITOR,   false, false},
    {"Storage",  "DSK",  KINORA_APP_STORAGE,  false, false},
    {"QuickSet", "QS",   KINORA_APP_HOME,     true,  false},
    {"Power",    "PWR",  KINORA_APP_HOME,     false, true}
};

static const char *app_title(kinora_app_id_t id) {
    switch (id) {
        case KINORA_APP_SETTINGS: return "Settings";
        case KINORA_APP_FILES: return "Files";
        case KINORA_APP_TERMINAL: return "Terminal";
        case KINORA_APP_SYSINFO: return "System Info";
        case KINORA_APP_EDITOR: return "Text Editor";
        case KINORA_APP_STORAGE: return "Storage";
        case KINORA_APP_HOME:
        default: return "Kinora-OS";
    }
}

static void draw_status_bar(kinora_surface_t *s) {
    kinora_fill_rect(s, (kinora_rect_t){0, 0, s->width, 42}, KINORA_COL_SURFACE);
    kinora_fill_rect(s, (kinora_rect_t){0, 41, s->width, 1}, KINORA_COL_BORDER);

    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    char clk[16];
    snprintf(clk, sizeof(clk), "%02d:%02d", tm_now.tm_hour, tm_now.tm_min);
    kinora_fill_circle(s, 20, 21, 5, KINORA_COL_CYAN);
    kinora_draw_text(s, 34, 13, clk, KINORA_COL_TEXT, 2);

    kinora_battery_t bat;
    kinora_read_battery(&bat);
    char right[32];
    if (bat.available && bat.capacity_pct >= 0) {
        snprintf(right, sizeof(right), "BAT %d%%%s", bat.capacity_pct, bat.charging ? "+" : "");
    } else {
        snprintf(right, sizeof(right), "BAT --");
    }
    uint32_t bat_col = (!bat.telemetry_valid) ? KINORA_COL_AMBER
                     : (bat.low_battery ? KINORA_COL_CRIMSON : KINORA_COL_EMERALD);
    kinora_draw_text(s, 396, 13, right, bat_col, 2);
}

static void draw_nav_bar(kinora_surface_t *s, const shell_state_t *st) {
    kinora_fill_rect(s, (kinora_rect_t){0, 912, s->width, 48}, KINORA_COL_SURFACE);
    kinora_fill_rect(s, (kinora_rect_t){0, 912, s->width, 1}, KINORA_COL_BORDER);

    kinora_draw_button(s, (kinora_rect_t){16, 918, 156, 36}, "Back", false, false);
    kinora_draw_button(s, (kinora_rect_t){192, 918, 156, 36}, "Home",
                       st->active_app == KINORA_APP_HOME && !st->shade_open && !st->power_menu_open,
                       false);
    bool in_text_app = !st->shade_open && !st->power_menu_open && !st->switcher_open &&
                       (st->active_app == KINORA_APP_TERMINAL || st->active_app == KINORA_APP_EDITOR);
    const char *right_lbl = in_text_app ? "OSK" : "Apps";
    kinora_draw_button(s, (kinora_rect_t){368, 918, 156, 36}, right_lbl,
                       st->switcher_open || (in_text_app && st->prefs.osk_visible), false);
}

static const char *g_osk_rows[3] = {
    "qwertyuiop",
    "asdfghjkl-",
    "zxcvbnm./"
};

static void draw_osk(kinora_surface_t *s) {
    kinora_fill_rect(s, (kinora_rect_t){0, 622, s->width, 290}, KINORA_COL_SURFACE);
    kinora_fill_rect(s, (kinora_rect_t){0, 622, s->width, 1}, KINORA_COL_BORDER);

    for (int r = 0; r < 3; r++) {
        const char *row = g_osk_rows[r];
        int len = (int)strlen(row);
        int key_w = 48;
        int gap = 4;
        int sx = (s->width - (len * key_w + (len - 1) * gap)) / 2;
        int y = 634 + r * 66;
        for (int c = 0; c < len; c++) {
            char lbl[2] = {row[c], '\0'};
            kinora_draw_button(s, (kinora_rect_t){sx + c * (key_w + gap), y, key_w, 56},
                               lbl, false, false);
        }
    }

    int y4 = 634 + 3 * 66;
    kinora_draw_button(s, (kinora_rect_t){14, y4, 110, 56}, "Bksp", false, false);
    kinora_draw_button(s, (kinora_rect_t){134, y4, 260, 56}, "Space", false, false);
    kinora_draw_button(s, (kinora_rect_t){404, y4, 122, 56}, "Enter", false, true);
}

static bool handle_osk_touch(shell_state_t *st, int x, int y) {
    if (!st->prefs.osk_visible || y < 622 || y >= 912) return false;
    for (int r = 0; r < 3; r++) {
        const char *row = g_osk_rows[r];
        int len = (int)strlen(row);
        int key_w = 48;
        int gap = 4;
        int sx = (KINORA_SCREEN_W - (len * key_w + (len - 1) * gap)) / 2;
        int ky = 634 + r * 66;
        for (int c = 0; c < len; c++) {
            if (kinora_rect_contains((kinora_rect_t){sx + c * (key_w + gap), ky, key_w, 56}, x, y)) {
                if (st->active_app == KINORA_APP_TERMINAL) kinora_app_terminal_key(row[c]);
                else if (st->active_app == KINORA_APP_EDITOR) kinora_app_editor_key(row[c]);
                return true;
            }
        }
    }
    int y4 = 634 + 3 * 66;
    char ch = 0;
    if (kinora_rect_contains((kinora_rect_t){14, y4, 110, 56}, x, y)) ch = '\b';
    else if (kinora_rect_contains((kinora_rect_t){134, y4, 260, 56}, x, y)) ch = ' ';
    else if (kinora_rect_contains((kinora_rect_t){404, y4, 122, 56}, x, y)) ch = '\n';

    if (ch != 0) {
        if (st->active_app == KINORA_APP_TERMINAL) kinora_app_terminal_key(ch);
        else if (st->active_app == KINORA_APP_EDITOR) kinora_app_editor_key(ch);
    }
    return true;
}

static void draw_home_screen(kinora_surface_t *s, const shell_state_t *st) {
    kinora_fill_rect(s, (kinora_rect_t){0, 42, s->width, 870}, KINORA_COL_BLACK);

    /* Hero Clock & System Pill */
    kinora_draw_card(s, (kinora_rect_t){16, 62, 508, 178}, NULL);
    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    char big_clk[16], date_line[64], info_line[96];
    snprintf(big_clk, sizeof(big_clk), "%02d:%02d", tm_now.tm_hour, tm_now.tm_min);
    strftime(date_line, sizeof(date_line), "%A, %b %d %Y", &tm_now);

    kinora_draw_text(s, 36, 86, big_clk, KINORA_COL_TEXT, 4);
    kinora_draw_text(s, 36, 134, date_line, KINORA_COL_CYAN, 2);

    kinora_meminfo_t mem;
    kinora_read_meminfo(&mem);
    uint64_t tot = mem.mem_total_kb / 1024;
    uint64_t used = (mem.mem_total_kb > mem.mem_available_kb)
                        ? (mem.mem_total_kb - mem.mem_available_kb) / 1024 : 0;
    snprintf(info_line, sizeof(info_line), "SM-J200G | RAM %llu/%llu MB | %s",
             (unsigned long long)used, (unsigned long long)tot, kinora_backend_name(st->bkind));
    kinora_draw_text(s, 36, 172, info_line, KINORA_COL_MUTED, 1);
    kinora_draw_text(s, 36, 198, "Kinora-OS v0.1.0-dev | Tap Status Bar for Quick Settings",
                     KINORA_COL_MUTED, 1);

    /* 4x2 Core Application Grid */
    for (int i = 0; i < 8; i++) {
        int col = i % 4;
        int row = i / 4;
        int x = 16 + col * 130;
        int y = 266 + row * 144;
        kinora_fill_rounded_rect(s, (kinora_rect_t){x, y, 118, 126}, 14,
                                 KINORA_COL_CARD, KINORA_COL_BORDER);
        kinora_fill_rounded_rect(s, (kinora_rect_t){x + 25, y + 18, 68, 56}, 12,
                                 KINORA_COL_SURFACE, KINORA_COL_CYAN);
        int tw = kinora_text_width(g_home_tiles[i].tag, 2);
        kinora_draw_text(s, x + 25 + (68 - tw) / 2, y + 38, g_home_tiles[i].tag, KINORA_COL_CYAN, 2);
        int nw = kinora_text_width(g_home_tiles[i].name, 1);
        kinora_draw_text(s, x + (118 - nw) / 2, y + 92, g_home_tiles[i].name, KINORA_COL_TEXT, 1);
    }

    /* Pinned Bottom Dock */
    kinora_fill_rounded_rect(s, (kinora_rect_t){16, 804, 508, 86}, 16,
                             KINORA_COL_SURFACE, KINORA_COL_BORDER);
    const char *dock_labels[4] = {"Term", "Files", "Config", "Edit"};
    for (int i = 0; i < 4; i++) {
        kinora_draw_button(s, (kinora_rect_t){28 + i * 124, 818, 112, 58},
                           dock_labels[i], false, i == 0);
    }
}

static void draw_quick_settings_shade(kinora_surface_t *s, const shell_state_t *st) {
    kinora_fill_rect(s, (kinora_rect_t){0, 42, s->width, 870}, KINORA_COL_BLACK);
    kinora_draw_card(s, (kinora_rect_t){16, 58, 508, 286}, "Quick Settings");

    kinora_draw_button(s, (kinora_rect_t){32, 108, 150, 62}, "WiFi:Off", false, false);
    kinora_draw_button(s, (kinora_rect_t){195, 108, 150, 62}, "Bright -", false, false);
    kinora_draw_button(s, (kinora_rect_t){358, 108, 150, 62}, "Bright +", false, false);
    kinora_draw_button(s, (kinora_rect_t){32, 184, 150, 62},
                       st->prefs.reduced_motion ? "Mot:Min" : "Mot:Std",
                       st->prefs.reduced_motion, false);
    kinora_draw_button(s, (kinora_rect_t){195, 184, 150, 62},
                       kinora_profile_name(st->prefs.cpu_profile), true, false);
    kinora_draw_button(s, (kinora_rect_t){358, 184, 150, 62}, "Power", false, true);

    char bline[64];
    snprintf(bline, sizeof(bline), "Display Brightness: %d%%", st->prefs.brightness_pct);
    kinora_draw_text(s, 32, 268, bline, KINORA_COL_TEXT, 1);
    kinora_draw_progress_bar(s, (kinora_rect_t){32, 290, 476, 16}, st->prefs.brightness_pct,
                             KINORA_COL_SURFACE, KINORA_COL_CYAN);

    kinora_draw_card(s, (kinora_rect_t){16, 360, 508, 220}, "Notifications");
    kinora_draw_text(s, 32, 408, "- Kinora-OS shell active (renderer-independent)", KINORA_COL_TEXT, 1);
    kinora_draw_text(s, 32, 438, "- Battery safety gate: verify SM5703 before charge", KINORA_COL_AMBER, 1);
    kinora_draw_text(s, 32, 468, "- Touch nav gesture bar active at bottom", KINORA_COL_CYAN, 1);

    kinora_draw_button(s, (kinora_rect_t){16, 600, 508, 56}, "Close Shade", false, false);
}

static void draw_power_menu(kinora_surface_t *s) {
    kinora_fill_rect(s, (kinora_rect_t){0, 42, s->width, 870}, KINORA_COL_BLACK);
    kinora_draw_card(s, (kinora_rect_t){36, 220, 468, 390}, "Power Menu (SM-J200G)");
    kinora_draw_button(s, (kinora_rect_t){60, 286, 420, 60}, "Suspend (mem)", false, false);
    kinora_draw_button(s, (kinora_rect_t){60, 362, 420, 60}, "Reboot System", false, false);
    kinora_draw_button(s, (kinora_rect_t){60, 438, 420, 60}, "Power Off", false, false);
    kinora_draw_button(s, (kinora_rect_t){60, 524, 420, 60}, "Cancel", false, true);
}

static void draw_switcher(kinora_surface_t *s, const shell_state_t *st) {
    kinora_fill_rect(s, (kinora_rect_t){0, 42, s->width, 870}, KINORA_COL_BLACK);
    kinora_draw_card(s, (kinora_rect_t){16, 62, 508, 620}, "Quick Switcher");
    kinora_app_id_t apps[6] = {
        KINORA_APP_SETTINGS, KINORA_APP_FILES, KINORA_APP_TERMINAL,
        KINORA_APP_SYSINFO, KINORA_APP_EDITOR, KINORA_APP_STORAGE
    };
    for (int i = 0; i < 6; i++) {
        kinora_draw_button(s, (kinora_rect_t){36, 118 + i * 78, 468, 62},
                           app_title(apps[i]), st->active_app == apps[i], false);
    }
    kinora_draw_button(s, (kinora_rect_t){36, 602, 468, 56}, "Close", false, true);
}

static void shell_render(kinora_backend_t *backend, shell_state_t *st) {
    kinora_surface_t *s = kinora_backend_surface(backend);
    draw_status_bar(s);

    if (st->power_menu_open) {
        draw_power_menu(s);
    } else if (st->shade_open) {
        draw_quick_settings_shade(s, st);
    } else if (st->switcher_open) {
        draw_switcher(s, st);
    } else if (st->active_app == KINORA_APP_HOME) {
        draw_home_screen(s, st);
    } else {
        kinora_draw_app_header(s, app_title(st->active_app), "Kinora-OS Native App", &st->back_btn_rect);
        switch (st->active_app) {
            case KINORA_APP_SETTINGS: kinora_app_settings_draw(s, &st->prefs); break;
            case KINORA_APP_FILES:    kinora_app_files_draw(s); break;
            case KINORA_APP_TERMINAL: kinora_app_terminal_draw(s, st->prefs.osk_visible); break;
            case KINORA_APP_SYSINFO:  kinora_app_sysinfo_draw(s, st->bkind); break;
            case KINORA_APP_EDITOR:   kinora_app_editor_draw(s, st->prefs.osk_visible); break;
            case KINORA_APP_STORAGE:  kinora_app_storage_draw(s); break;
            default: break;
        }
        if (st->prefs.osk_visible &&
            (st->active_app == KINORA_APP_TERMINAL || st->active_app == KINORA_APP_EDITOR)) {
            draw_osk(s);
        }
    }

    draw_nav_bar(s, st);
    kinora_backend_present(backend);
}

static void open_app(shell_state_t *st, kinora_app_id_t app) {
    st->active_app = app;
    st->shade_open = false;
    st->power_menu_open = false;
    st->switcher_open = false;
    if (app == KINORA_APP_TERMINAL) {
        kinora_app_terminal_init();
        st->prefs.osk_visible = true;
    } else if (app == KINORA_APP_EDITOR) {
        kinora_app_editor_open(st->prefs.editor_path);
        st->prefs.osk_visible = true;
    } else {
        st->prefs.osk_visible = false;
    }
    if (app == KINORA_APP_FILES) {
        kinora_app_files_init(NULL);
    }
}

static void handle_touch_up(shell_state_t *st, int x, int y) {
    /* Status bar tap toggles Quick Settings Shade */
    if (y < 42) {
        st->shade_open = !st->shade_open;
        st->power_menu_open = false;
        st->switcher_open = false;
        return;
    }

    /* Bottom Navigation Bar */
    if (y >= 912) {
        if (x < 180) {
            if (st->power_menu_open) st->power_menu_open = false;
            else if (st->shade_open) st->shade_open = false;
            else if (st->switcher_open) st->switcher_open = false;
            else st->active_app = KINORA_APP_HOME;
        } else if (x < 360) {
            open_app(st, KINORA_APP_HOME);
        } else {
            if (st->active_app == KINORA_APP_TERMINAL || st->active_app == KINORA_APP_EDITOR) {
                st->prefs.osk_visible = !st->prefs.osk_visible;
            } else {
                st->switcher_open = !st->switcher_open;
                st->shade_open = false;
                st->power_menu_open = false;
            }
        }
        return;
    }

    if (st->power_menu_open) {
        if (kinora_rect_contains((kinora_rect_t){60, 524, 420, 60}, x, y)) {
            st->power_menu_open = false;
        }
        return;
    }

    if (st->shade_open) {
        if (kinora_rect_contains((kinora_rect_t){195, 108, 150, 62}, x, y)) {
            st->prefs.brightness_pct = st->prefs.brightness_pct > 15 ? st->prefs.brightness_pct - 15 : 10;
            kinora_set_backlight_pct(st->prefs.brightness_pct);
        } else if (kinora_rect_contains((kinora_rect_t){358, 108, 150, 62}, x, y)) {
            st->prefs.brightness_pct = st->prefs.brightness_pct < 85 ? st->prefs.brightness_pct + 15 : 100;
            kinora_set_backlight_pct(st->prefs.brightness_pct);
        } else if (kinora_rect_contains((kinora_rect_t){32, 184, 150, 62}, x, y)) {
            st->prefs.reduced_motion = !st->prefs.reduced_motion;
        } else if (kinora_rect_contains((kinora_rect_t){358, 184, 150, 62}, x, y)) {
            st->shade_open = false;
            st->power_menu_open = true;
        } else if (kinora_rect_contains((kinora_rect_t){16, 600, 508, 56}, x, y)) {
            st->shade_open = false;
        }
        return;
    }

    if (st->switcher_open) {
        kinora_app_id_t apps[6] = {
            KINORA_APP_SETTINGS, KINORA_APP_FILES, KINORA_APP_TERMINAL,
            KINORA_APP_SYSINFO, KINORA_APP_EDITOR, KINORA_APP_STORAGE
        };
        for (int i = 0; i < 6; i++) {
            if (kinora_rect_contains((kinora_rect_t){36, 118 + i * 78, 468, 62}, x, y)) {
                open_app(st, apps[i]);
                return;
            }
        }
        if (kinora_rect_contains((kinora_rect_t){36, 602, 468, 56}, x, y)) {
            st->switcher_open = false;
        }
        return;
    }

    if (st->active_app == KINORA_APP_HOME) {
        for (int i = 0; i < 8; i++) {
            int col = i % 4;
            int row = i / 4;
            kinora_rect_t tile = {16 + col * 130, 266 + row * 144, 118, 126};
            if (kinora_rect_contains(tile, x, y)) {
                if (g_home_tiles[i].is_action_shade) st->shade_open = true;
                else if (g_home_tiles[i].is_action_power) st->power_menu_open = true;
                else open_app(st, g_home_tiles[i].app_id);
                return;
            }
        }
        const kinora_app_id_t dock[4] = {
            KINORA_APP_TERMINAL, KINORA_APP_FILES, KINORA_APP_SETTINGS, KINORA_APP_EDITOR
        };
        for (int i = 0; i < 4; i++) {
            if (kinora_rect_contains((kinora_rect_t){28 + i * 124, 818, 112, 58}, x, y)) {
                open_app(st, dock[i]);
                return;
            }
        }
        return;
    }

    if (kinora_rect_contains(st->back_btn_rect, x, y)) {
        open_app(st, KINORA_APP_HOME);
        return;
    }

    if (handle_osk_touch(st, x, y)) return;

    switch (st->active_app) {
        case KINORA_APP_SETTINGS:
            (void)kinora_app_settings_touch(x, y, &st->prefs);
            break;
        case KINORA_APP_FILES: {
            kinora_app_id_t sw = st->active_app;
            if (kinora_app_files_touch(x, y, &st->prefs, &sw) && sw != st->active_app) {
                open_app(st, sw);
            }
            break;
        }
        case KINORA_APP_TERMINAL:
            (void)kinora_app_terminal_touch(x, y, st->prefs.osk_visible);
            break;
        case KINORA_APP_SYSINFO:
            (void)kinora_app_sysinfo_touch(x, y);
            break;
        case KINORA_APP_EDITOR:
            (void)kinora_app_editor_touch(x, y, st->prefs.osk_visible);
            break;
        case KINORA_APP_STORAGE:
            (void)kinora_app_storage_touch(x, y);
            break;
        default:
            break;
    }
}

static int run_smoke_script(kinora_backend_t *backend, shell_state_t *st, const char *out_dir) {
    char path[256];
    shell_render(backend, st);
    snprintf(path, sizeof(path), "%s/01-home.ppm", out_dir);
    kinora_backend_dump_ppm(backend, path);

    /* Tap SysInfo tile (col 3, row 0) */
    handle_touch_up(st, 16 + 3 * 130 + 40, 266 + 40);
    shell_render(backend, st);
    snprintf(path, sizeof(path), "%s/02-sysinfo.ppm", out_dir);
    kinora_backend_dump_ppm(backend, path);

    /* Tap Home in nav bar */
    handle_touch_up(st, 260, 930);
    /* Tap Settings tile (col 0, row 0) */
    handle_touch_up(st, 40, 300);
    shell_render(backend, st);
    snprintf(path, sizeof(path), "%s/03-settings.ppm", out_dir);
    kinora_backend_dump_ppm(backend, path);

    /* Tap Home then Terminal tile (col 2, row 0) */
    handle_touch_up(st, 260, 930);
    handle_touch_up(st, 16 + 2 * 130 + 40, 300);
    /* Tap 'ls' button in Terminal */
    handle_touch_up(st, 40, 140);
    shell_render(backend, st);
    snprintf(path, sizeof(path), "%s/04-terminal-osk.ppm", out_dir);
    kinora_backend_dump_ppm(backend, path);

    /* Tap status bar to open Quick Settings Shade */
    handle_touch_up(st, 100, 20);
    shell_render(backend, st);
    snprintf(path, sizeof(path), "%s/05-quick-settings.ppm", out_dir);
    kinora_backend_dump_ppm(backend, path);

    /* Close Shade -> Tap Home -> Open Files tile (col 1, row 0) */
    handle_touch_up(st, 260, 620);
    handle_touch_up(st, 260, 930);
    handle_touch_up(st, 16 + 1 * 130 + 40, 266 + 40);
    shell_render(backend, st);
    snprintf(path, sizeof(path), "%s/06-files.ppm", out_dir);
    kinora_backend_dump_ppm(backend, path);

    /* Home -> Editor tile (col 0, row 1) */
    handle_touch_up(st, 260, 930);
    handle_touch_up(st, 16 + 0 * 130 + 40, 266 + 144 + 40);
    shell_render(backend, st);
    snprintf(path, sizeof(path), "%s/07-editor.ppm", out_dir);
    kinora_backend_dump_ppm(backend, path);

    /* Home -> Storage tile (col 1, row 1) */
    handle_touch_up(st, 260, 930);
    handle_touch_up(st, 16 + 1 * 130 + 40, 266 + 144 + 40);
    shell_render(backend, st);
    snprintf(path, sizeof(path), "%s/08-storage.ppm", out_dir);
    kinora_backend_dump_ppm(backend, path);

    /* Tap Apps button in nav bar -> App Switcher */
    handle_touch_up(st, 420, 930);
    shell_render(backend, st);
    snprintf(path, sizeof(path), "%s/09-switcher.ppm", out_dir);
    kinora_backend_dump_ppm(backend, path);

    /* Close Switcher -> Tap Home -> Tap Power tile (col 3, row 1) */
    handle_touch_up(st, 260, 620);
    handle_touch_up(st, 260, 930);
    handle_touch_up(st, 16 + 3 * 130 + 40, 266 + 144 + 40);
    shell_render(backend, st);
    snprintf(path, sizeof(path), "%s/10-power-menu.ppm", out_dir);
    kinora_backend_dump_ppm(backend, path);

    kinora_app_terminal_shutdown();
    return 0;
}

int main(int argc, char **argv) {
    kinora_backend_kind_t req_kind = KINORA_BACKEND_AUTO;
    const char *dump_ppm = NULL;
    const char *smoke_dir = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--headless") == 0) req_kind = KINORA_BACKEND_HEADLESS;
        else if (strcmp(argv[i], "--fbdev") == 0) req_kind = KINORA_BACKEND_FBDEV;
        else if (strcmp(argv[i], "--drm") == 0) req_kind = KINORA_BACKEND_DRM;
        else if (strcmp(argv[i], "--auto") == 0) req_kind = KINORA_BACKEND_AUTO;
        else if (strcmp(argv[i], "--dump-ppm") == 0 && i + 1 < argc) dump_ppm = argv[++i];
        else if (strcmp(argv[i], "--smoke-script") == 0 && i + 1 < argc) {
            req_kind = KINORA_BACKEND_HEADLESS;
            smoke_dir = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0) {
            printf("Usage: kinora-shell [--auto|--drm|--fbdev|--headless] [--dump-ppm FILE] [--smoke-script DIR]\n");
            return 0;
        }
    }

    kinora_backend_t *backend = kinora_backend_open(req_kind);
    if (!backend) {
        fprintf(stderr, "[kinora-shell] Failed to open display backend (%s)\n",
                kinora_backend_name(req_kind));
        return 1;
    }

    shell_state_t st;
    memset(&st, 0, sizeof(st));
    st.active_app = KINORA_APP_HOME;
    st.bkind = kinora_backend_active_kind(backend);
    st.prefs.brightness_pct = 65;
    st.prefs.cpu_profile = KINORA_PROFILE_BALANCED;
    snprintf(st.prefs.editor_path, sizeof(st.prefs.editor_path), "/tmp/kinora-note.txt");

    if (smoke_dir) {
        int rc = run_smoke_script(backend, &st, smoke_dir);
        kinora_backend_close(backend);
        return rc;
    }

    shell_render(backend, &st);
    if (dump_ppm) {
        int rc = kinora_backend_dump_ppm(backend, dump_ppm);
        kinora_backend_close(backend);
        return rc == 0 ? 0 : 1;
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    while (g_running) {
        kinora_event_t evt;
        int got = kinora_backend_poll_event(backend, &evt, 1000);
        if (got > 0) {
            if (evt.type == KINORA_EVT_QUIT) break;
            if (evt.type == KINORA_EVT_TOUCH_UP) {
                handle_touch_up(&st, evt.x, evt.y);
                shell_render(backend, &st);
            } else if (evt.type == KINORA_EVT_KEY_DOWN) {
                if (evt.key == KINORA_KEY_HOME) {
                    open_app(&st, KINORA_APP_HOME);
                } else if (evt.key == KINORA_KEY_BACK) {
                    if (st.shade_open) st.shade_open = false;
                    else if (st.power_menu_open) st.power_menu_open = false;
                    else open_app(&st, KINORA_APP_HOME);
                } else if (evt.key == KINORA_KEY_POWER) {
                    st.power_menu_open = !st.power_menu_open;
                }
                shell_render(backend, &st);
            }
        }
    }

    kinora_app_terminal_shutdown();
    kinora_backend_close(backend);
    return 0;
}
