#define _POSIX_C_SOURCE 200809L
#include "../common/kinora_apps.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define MAX_FILE_ENTRIES 10

typedef struct {
    char name[128];
    bool is_dir;
    off_t size;
} file_entry_t;

static char g_cwd[256] = ".";
static file_entry_t g_entries[MAX_FILE_ENTRIES];
static int g_entry_count = 0;

static void refresh_dir(void) {
    g_entry_count = 0;
    DIR *d = opendir(g_cwd);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && g_entry_count < MAX_FILE_ENTRIES) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
        file_entry_t *e = &g_entries[g_entry_count];
        snprintf(e->name, sizeof(e->name), "%.127s", de->d_name);
        char full[512];
        struct stat st;
        if (snprintf(full, sizeof(full), "%s/%s", g_cwd, de->d_name) < (int)sizeof(full) &&
            stat(full, &st) == 0) {
            e->is_dir = S_ISDIR(st.st_mode);
            e->size = st.st_size;
        } else {
            e->is_dir = false;
            e->size = 0;
        }
        g_entry_count++;
    }
    closedir(d);
}

void kinora_app_files_init(const char *start_dir) {
    const char *env = getenv("KINORA_FILES_ROOT");
    if (start_dir && start_dir[0]) snprintf(g_cwd, sizeof(g_cwd), "%s", start_dir);
    else if (env && env[0]) snprintf(g_cwd, sizeof(g_cwd), "%s", env);
    else snprintf(g_cwd, sizeof(g_cwd), "/");
    refresh_dir();
}

void kinora_app_files_draw(kinora_surface_t *s) {
    kinora_fill_rect(s, (kinora_rect_t){0, 114, s->width, s->height - 144}, KINORA_COL_BLACK);

    kinora_fill_rounded_rect(s, (kinora_rect_t){16, 126, 408, 42}, 8, KINORA_COL_SURFACE, KINORA_COL_BORDER);
    kinora_draw_text_clipped(s, (kinora_rect_t){24, 132, 392, 32}, 26, 140, g_cwd, KINORA_COL_CYAN, 1);
    kinora_draw_button(s, (kinora_rect_t){436, 126, 88, 42}, "Up", false, false);

    for (int i = 0; i < g_entry_count; i++) {
        int y = 182 + i * 68;
        if (y + 60 > s->height - 40) break;
        kinora_fill_rounded_rect(s, (kinora_rect_t){16, y, 508, 58}, 10, KINORA_COL_CARD, KINORA_COL_BORDER);
        const char *tag = g_entries[i].is_dir ? "[DIR]" : "[FIL]";
        kinora_draw_text(s, 28, y + 20, tag,
                         g_entries[i].is_dir ? KINORA_COL_CYAN : KINORA_COL_MUTED, 1);
        kinora_draw_text_clipped(s, (kinora_rect_t){82, y + 10, 320, 36}, 82, y + 18,
                                 g_entries[i].name, KINORA_COL_TEXT, 2);
        if (!g_entries[i].is_dir) {
            char sz[32];
            snprintf(sz, sizeof(sz), "%lld B", (long long)g_entries[i].size);
            kinora_draw_text(s, 412, y + 22, sz, KINORA_COL_MUTED, 1);
        }
    }
}

bool kinora_app_files_touch(int x, int y, kinora_shell_prefs_t *prefs, kinora_app_id_t *switch_app) {
    if (kinora_rect_contains((kinora_rect_t){436, 126, 88, 42}, x, y)) {
        char *slash = strrchr(g_cwd, '/');
        if (slash && slash != g_cwd) *slash = '\0';
        else if (slash == g_cwd) g_cwd[1] = '\0';
        refresh_dir();
        return true;
    }

    for (int i = 0; i < g_entry_count; i++) {
        int ry = 182 + i * 68;
        if (kinora_rect_contains((kinora_rect_t){16, ry, 508, 58}, x, y)) {
            char next[512];
            if (strcmp(g_cwd, "/") == 0) snprintf(next, sizeof(next), "/%s", g_entries[i].name);
            else snprintf(next, sizeof(next), "%s/%s", g_cwd, g_entries[i].name);

            if (g_entries[i].is_dir) {
                if (strlen(next) < sizeof(g_cwd)) {
                    memcpy(g_cwd, next, strlen(next) + 1);
                    refresh_dir();
                }
            } else if (prefs && switch_app) {
                if (strlen(next) < sizeof(prefs->editor_path)) {
                    memcpy(prefs->editor_path, next, strlen(next) + 1);
                }
                kinora_app_editor_open(prefs->editor_path);
                *switch_app = KINORA_APP_EDITOR;
            }
            return true;
        }
    }
    return false;
}
