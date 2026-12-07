#include "../common/kinora_apps.h"

#include <stdio.h>

void kinora_app_settings_draw(kinora_surface_t *s, const kinora_shell_prefs_t *prefs) {
    kinora_fill_rect(s, (kinora_rect_t){0, 114, s->width, s->height - 144}, KINORA_COL_BLACK);

    char line[96];

    /* Display Brightness Card */
    kinora_draw_card(s, (kinora_rect_t){16, 130, 508, 150}, "Display (540x960 AMOLED)");
    snprintf(line, sizeof(line), "Brightness: %d%%", prefs->brightness_pct);
    kinora_draw_text(s, 32, 174, line, KINORA_COL_TEXT, 2);
    kinora_draw_progress_bar(s, (kinora_rect_t){32, 206, 300, 18}, prefs->brightness_pct,
                             KINORA_COL_SURFACE, KINORA_COL_CYAN);
    kinora_draw_button(s, (kinora_rect_t){350, 194, 70, 44}, "-", false, false);
    kinora_draw_button(s, (kinora_rect_t){432, 194, 70, 44}, "+", false, false);

    /* Motion & UI Card */
    kinora_draw_card(s, (kinora_rect_t){16, 296, 508, 110}, "Motion & Rendering");
    kinora_draw_text(s, 32, 344, "Reduced Motion Mode", KINORA_COL_TEXT, 2);
    kinora_draw_toggle(s, 444, 340, prefs->reduced_motion);

    /* CPU Power Profile Card */
    kinora_draw_card(s, (kinora_rect_t){16, 422, 508, 140}, "CPU Power Profile");
    kinora_draw_button(s, (kinora_rect_t){32, 472, 144, 52}, "Save",
                       prefs->cpu_profile == KINORA_PROFILE_POWERSAVE, false);
    kinora_draw_button(s, (kinora_rect_t){194, 472, 148, 52}, "Bal",
                       prefs->cpu_profile == KINORA_PROFILE_BALANCED, false);
    kinora_draw_button(s, (kinora_rect_t){358, 472, 144, 52}, "Perf",
                       prefs->cpu_profile == KINORA_PROFILE_PERFORMANCE, false);

    /* Hardware Limitations Summary */
    kinora_draw_card(s, (kinora_rect_t){16, 578, 508, 160}, "Hardware Support Scope");
    kinora_draw_text(s, 32, 622, "Wi-Fi / BT: User-extracted Broadcom blobs", KINORA_COL_MUTED, 1);
    kinora_draw_text(s, 32, 646, "Cellular:   Shannon LTE Unsupported (v1.0)", KINORA_COL_AMBER, 1);
    kinora_draw_text(s, 32, 670, "Camera/Vk:  Excluded in v1.0 scope", KINORA_COL_MUTED, 1);
    kinora_draw_text(s, 32, 694, "Theme:      True-Black #000000 AMOLED", KINORA_COL_CYAN, 1);
}

bool kinora_app_settings_touch(int x, int y, kinora_shell_prefs_t *prefs) {
    if (kinora_rect_contains((kinora_rect_t){350, 194, 70, 44}, x, y)) {
        prefs->brightness_pct -= 10;
        if (prefs->brightness_pct < 10) prefs->brightness_pct = 10;
        kinora_set_backlight_pct(prefs->brightness_pct);
        return true;
    }
    if (kinora_rect_contains((kinora_rect_t){432, 194, 70, 44}, x, y)) {
        prefs->brightness_pct += 10;
        if (prefs->brightness_pct > 100) prefs->brightness_pct = 100;
        kinora_set_backlight_pct(prefs->brightness_pct);
        return true;
    }
    if (kinora_rect_contains((kinora_rect_t){436, 332, 72, 46}, x, y)) {
        prefs->reduced_motion = !prefs->reduced_motion;
        return true;
    }
    if (kinora_rect_contains((kinora_rect_t){32, 472, 144, 52}, x, y)) {
        prefs->cpu_profile = KINORA_PROFILE_POWERSAVE;
        kinora_apply_cpu_profile(prefs->cpu_profile, false);
        return true;
    }
    if (kinora_rect_contains((kinora_rect_t){194, 472, 148, 52}, x, y)) {
        prefs->cpu_profile = KINORA_PROFILE_BALANCED;
        kinora_apply_cpu_profile(prefs->cpu_profile, false);
        return true;
    }
    if (kinora_rect_contains((kinora_rect_t){358, 472, 144, 52}, x, y)) {
        kinora_battery_t bat;
        kinora_read_battery(&bat);
        if (bat.telemetry_valid && !bat.thermal_warning) {
            prefs->cpu_profile = KINORA_PROFILE_PERFORMANCE;
            kinora_apply_cpu_profile(prefs->cpu_profile, false);
        }
        return true;
    }
    return false;
}
