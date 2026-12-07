#define _POSIX_C_SOURCE 200809L
#include "../common/kinora_apps.h"

#include <stdio.h>
#include <sys/statvfs.h>

static void draw_mount_card(kinora_surface_t *s, int y, const char *label, const char *path) {
    kinora_draw_card(s, (kinora_rect_t){16, y, 508, 124}, label);
    struct statvfs st;
    char line[128];
    if (statvfs(path, &st) == 0 && st.f_blocks > 0) {
        unsigned long long total_mb = ((unsigned long long)st.f_blocks * st.f_frsize) / (1024ULL * 1024ULL);
        unsigned long long free_mb = ((unsigned long long)st.f_bavail * st.f_frsize) / (1024ULL * 1024ULL);
        unsigned long long used_mb = total_mb > free_mb ? total_mb - free_mb : 0;
        int pct = total_mb > 0 ? (int)((used_mb * 100ULL) / total_mb) : 0;
        snprintf(line, sizeof(line), "%s  (%llu / %llu MB used, %d%%)", path, used_mb, total_mb, pct);
        kinora_draw_text(s, 32, y + 48, line, KINORA_COL_TEXT, 1);
        kinora_draw_progress_bar(s, (kinora_rect_t){32, y + 76, 476, 18}, pct,
                                 KINORA_COL_SURFACE, pct > 85 ? KINORA_COL_CRIMSON : KINORA_COL_COBALT);
    } else {
        snprintf(line, sizeof(line), "%s: Not mounted", path);
        kinora_draw_text(s, 32, y + 52, line, KINORA_COL_MUTED, 1);
    }
}

void kinora_app_storage_draw(kinora_surface_t *s) {
    kinora_fill_rect(s, (kinora_rect_t){0, 114, s->width, s->height - 144}, KINORA_COL_BLACK);
    draw_mount_card(s, 130, "Root Filesystem (/)", "/");
    draw_mount_card(s, 270, "Temporary RAM (/tmp)", "/tmp");
    draw_mount_card(s, 410, "User Data (/home)", "/home");

    kinora_draw_card(s, (kinora_rect_t){16, 550, 508, 150}, "eMMC Wear Protection Policy");
    kinora_draw_text(s, 32, 594, "Mount flags: ext4 noatime, periodic fstrim", KINORA_COL_TEXT, 1);
    kinora_draw_text(s, 32, 620, "Swap policy: zRAM in RAM only (no eMMC swap)", KINORA_COL_EMERALD, 1);
    kinora_draw_text(s, 32, 646, "Log cap:     4 MB tmpfs ring under /var/log", KINORA_COL_MUTED, 1);
}

bool kinora_app_storage_touch(int x, int y) {
    (void)x;
    (void)y;
    return false;
}
