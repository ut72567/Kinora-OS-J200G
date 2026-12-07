#define _POSIX_C_SOURCE 200809L
#include "../common/kinora_apps.h"

#include <stdio.h>
#include <sys/utsname.h>

void kinora_app_sysinfo_draw(kinora_surface_t *s, kinora_backend_kind_t bkind) {
    kinora_fill_rect(s, (kinora_rect_t){0, 114, s->width, s->height - 144}, KINORA_COL_BLACK);

    kinora_meminfo_t mem;
    kinora_battery_t bat;
    kinora_read_meminfo(&mem);
    kinora_read_battery(&bat);

    struct utsname uts;
    uname(&uts);

    char line[256];
    kinora_draw_card(s, (kinora_rect_t){16, 130, 508, 170}, "Device & Kernel");
    kinora_draw_text(s, 32, 174, "Model:   SM-J200G (j2elte / Exynos 3475)", KINORA_COL_TEXT, 1);
    snprintf(line, sizeof(line), "Kernel:  %s %s (%s)", uts.sysname, uts.release, uts.machine);
    kinora_draw_text(s, 32, 198, line, KINORA_COL_MUTED, 1);
    snprintf(line, sizeof(line), "Display: 540x960 AMOLED (%s)", kinora_backend_name(bkind));
    kinora_draw_text(s, 32, 222, line, KINORA_COL_MUTED, 1);
    kinora_draw_text(s, 32, 246, "CPU:     4x ARM Cortex-A7 @ 403-1300 MHz", KINORA_COL_MUTED, 1);
    kinora_draw_text(s, 32, 270, "GPU:     Mali-T720 MP1 (SW 2D Primary)", KINORA_COL_MUTED, 1);

    /* Memory & zRAM card */
    kinora_draw_card(s, (kinora_rect_t){16, 316, 508, 170}, "Memory & zRAM");
    uint64_t total_mb = mem.mem_total_kb / 1024;
    uint64_t avail_mb = mem.mem_available_kb / 1024;
    uint64_t used_mb = (total_mb > avail_mb) ? (total_mb - avail_mb) : 0;
    int ram_pct = (total_mb > 0) ? (int)((used_mb * 100) / total_mb) : 0;

    snprintf(line, sizeof(line), "RAM Used: %llu / %llu MB (%d%%)",
             (unsigned long long)used_mb, (unsigned long long)total_mb, ram_pct);
    kinora_draw_text(s, 32, 362, line, KINORA_COL_TEXT, 1);
    kinora_draw_progress_bar(s, (kinora_rect_t){32, 384, 476, 16}, ram_pct,
                             KINORA_COL_SURFACE, ram_pct > 80 ? KINORA_COL_AMBER : KINORA_COL_CYAN);

    uint64_t sw_tot = mem.swap_total_kb / 1024;
    uint64_t sw_used = (mem.swap_total_kb > mem.swap_free_kb)
                           ? (mem.swap_total_kb - mem.swap_free_kb) / 1024 : 0;
    snprintf(line, sizeof(line), "zRAM Swap: %llu / %llu MB",
             (unsigned long long)sw_used, (unsigned long long)sw_tot);
    kinora_draw_text(s, 32, 424, line, KINORA_COL_MUTED, 1);
    kinora_draw_text(s, 32, 448, "Idle Budget Target: < 220 MB RSS", KINORA_COL_EMERALD, 1);

    /* Battery & Safety Telemetry card */
    kinora_draw_card(s, (kinora_rect_t){16, 502, 508, 170}, "Power & Battery Safety");
    if (bat.available) {
        snprintf(line, sizeof(line), "Supply: %s | Status: %s", bat.supply_name, bat.status);
        kinora_draw_text(s, 32, 548, line, KINORA_COL_TEXT, 1);
        snprintf(line, sizeof(line), "Charge: %d%% | %lld mV | Temp: %.1f C",
                 bat.capacity_pct, (long long)(bat.voltage_uv / 1000),
                 bat.temp_deci_c / 10.0);
        kinora_draw_text(s, 32, 576, line, KINORA_COL_MUTED, 1);
        kinora_draw_text(s, 32, 608,
                         bat.telemetry_valid ? "Safety: SM5703/Power Telemetry Valid"
                                             : "Safety: UNVERIFIED TELEMETRY (Read-Only)",
                         bat.telemetry_valid ? KINORA_COL_EMERALD : KINORA_COL_AMBER, 1);
    } else {
        kinora_draw_text(s, 32, 548, "No battery power_supply sysfs detected.", KINORA_COL_AMBER, 1);
        kinora_draw_text(s, 32, 576, "Safety: Unattended charging NOT permitted.", KINORA_COL_CRIMSON, 1);
    }
}

bool kinora_app_sysinfo_touch(int x, int y) {
    (void)x;
    (void)y;
    return false;
}
