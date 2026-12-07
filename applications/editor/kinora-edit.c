#include "../common/kinora_apps.h"

#include <stdio.h>
#include <string.h>

#define EDIT_BUF_MAX 2048

static char g_edit_path[256] = "/tmp/kinora-note.txt";
static char g_edit_buf[EDIT_BUF_MAX] = "Kinora-OS J200G Note\nEdit via OSK below.\n";
static size_t g_edit_len = 0;
static char g_status_msg[64] = "Ready";

void kinora_app_editor_open(const char *path) {
    if (path && path[0]) snprintf(g_edit_path, sizeof(g_edit_path), "%s", path);
    FILE *f = fopen(g_edit_path, "r");
    if (f) {
        size_t n = fread(g_edit_buf, 1, EDIT_BUF_MAX - 1, f);
        g_edit_buf[n] = '\0';
        g_edit_len = n;
        fclose(f);
        snprintf(g_status_msg, sizeof(g_status_msg), "Loaded (%zu B)", n);
    } else {
        g_edit_len = strlen(g_edit_buf);
        snprintf(g_status_msg, sizeof(g_status_msg), "New file");
    }
}

void kinora_app_editor_draw(kinora_surface_t *s, bool osk_visible) {
    if (g_edit_len == 0) g_edit_len = strlen(g_edit_buf);
    int area_h = osk_visible ? (622 - 114) : (s->height - 144 - 16);
    kinora_fill_rect(s, (kinora_rect_t){0, 114, s->width, area_h}, KINORA_COL_BLACK);

    kinora_draw_text_clipped(s, (kinora_rect_t){16, 126, 360, 28}, 18, 132, g_edit_path, KINORA_COL_CYAN, 1);
    kinora_draw_text(s, 18, 148, g_status_msg, KINORA_COL_MUTED, 1);
    kinora_draw_button(s, (kinora_rect_t){416, 122, 108, 40}, "Save", false, true);

    int box_h = osk_visible ? 438 : (s->height - 216);
    kinora_fill_rounded_rect(s, (kinora_rect_t){14, 170, 512, box_h}, 10,
                             KINORA_COL_SURFACE, KINORA_COL_BORDER);

    int y = 184;
    const char *p = g_edit_buf;
    while (*p && y < 170 + box_h - 16) {
        char line[64];
        int len = 0;
        while (*p && *p != '\n' && len < 58) {
            line[len++] = *p++;
        }
        line[len] = '\0';
        if (*p == '\n') p++;
        kinora_draw_text(s, 24, y, line, KINORA_COL_TEXT, 1);
        y += 18;
    }
}

void kinora_app_editor_key(char ch) {
    if (g_edit_len == 0) g_edit_len = strlen(g_edit_buf);
    if (ch == '\b' || ch == 0x7f) {
        if (g_edit_len > 0) g_edit_buf[--g_edit_len] = '\0';
        return;
    }
    if (g_edit_len + 1 < EDIT_BUF_MAX) {
        g_edit_buf[g_edit_len++] = ch;
        g_edit_buf[g_edit_len] = '\0';
    }
}

bool kinora_app_editor_touch(int x, int y, bool osk_visible) {
    (void)osk_visible;
    if (kinora_rect_contains((kinora_rect_t){416, 122, 108, 40}, x, y)) {
        FILE *f = fopen(g_edit_path, "w");
        if (f) {
            fwrite(g_edit_buf, 1, g_edit_len, f);
            fclose(f);
            snprintf(g_status_msg, sizeof(g_status_msg), "Saved (%zu B)", g_edit_len);
        } else {
            snprintf(g_status_msg, sizeof(g_status_msg), "Save failed (read-only?)");
        }
        return true;
    }
    return false;
}
