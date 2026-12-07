#ifndef KINORA_APPS_H
#define KINORA_APPS_H

#include "../../system/common/kinora_sysfs.h"
#include "../../ui/libkinora-ui/include/kinora_ui.h"

typedef enum {
    KINORA_APP_HOME = 0,
    KINORA_APP_SETTINGS,
    KINORA_APP_FILES,
    KINORA_APP_TERMINAL,
    KINORA_APP_SYSINFO,
    KINORA_APP_EDITOR,
    KINORA_APP_STORAGE,
    KINORA_APP_COUNT
} kinora_app_id_t;

typedef struct {
    bool reduced_motion;
    bool osk_visible;
    int brightness_pct;
    kinora_cpu_profile_t cpu_profile;
    char editor_path[256];
} kinora_shell_prefs_t;

/* Embedded app lifecycle inside kinora-shell (or standalone runner) */
void kinora_app_sysinfo_draw(kinora_surface_t *s, kinora_backend_kind_t bkind);
bool kinora_app_sysinfo_touch(int x, int y);

void kinora_app_settings_draw(kinora_surface_t *s, const kinora_shell_prefs_t *prefs);
bool kinora_app_settings_touch(int x, int y, kinora_shell_prefs_t *prefs);

void kinora_app_storage_draw(kinora_surface_t *s);
bool kinora_app_storage_touch(int x, int y);

void kinora_app_files_init(const char *start_dir);
void kinora_app_files_draw(kinora_surface_t *s);
bool kinora_app_files_touch(int x, int y, kinora_shell_prefs_t *prefs, kinora_app_id_t *switch_app);

void kinora_app_terminal_init(void);
void kinora_app_terminal_draw(kinora_surface_t *s, bool osk_visible);
bool kinora_app_terminal_touch(int x, int y, bool osk_visible);
void kinora_app_terminal_key(char ch);
void kinora_app_terminal_shutdown(void);

void kinora_app_editor_open(const char *path);
void kinora_app_editor_draw(kinora_surface_t *s, bool osk_visible);
bool kinora_app_editor_touch(int x, int y, bool osk_visible);
void kinora_app_editor_key(char ch);

#endif /* KINORA_APPS_H */
