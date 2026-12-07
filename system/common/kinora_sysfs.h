#ifndef KINORA_SYSFS_H
#define KINORA_SYSFS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    bool available;
    bool telemetry_valid;
    bool charging;
    bool thermal_warning;
    bool low_battery;
    char supply_name[64];
    char status[32];
    int capacity_pct;
    int64_t voltage_uv;
    int64_t current_ua;
    int temp_deci_c;
} kinora_battery_t;

typedef struct {
    bool available;
    char path[256];
    int brightness;
    int max_brightness;
    int percent;
} kinora_backlight_t;

typedef struct {
    uint64_t mem_total_kb;
    uint64_t mem_available_kb;
    uint64_t swap_total_kb;
    uint64_t swap_free_kb;
} kinora_meminfo_t;

typedef enum {
    KINORA_PROFILE_POWERSAVE = 0,
    KINORA_PROFILE_BALANCED = 1,
    KINORA_PROFILE_PERFORMANCE = 2
} kinora_cpu_profile_t;

const char *kinora_sysfs_root(void);
const char *kinora_run_dir(void);

int kinora_join_path(char *dst, size_t dst_sz, const char *root, const char *rel);
int kinora_read_str(const char *path, char *buf, size_t buf_sz);
int kinora_read_i64(const char *path, int64_t *out);
int kinora_write_str(const char *path, const char *val);

int kinora_read_battery(kinora_battery_t *out);
int kinora_read_backlight(kinora_backlight_t *out);
int kinora_set_backlight_pct(int pct);
int kinora_read_meminfo(kinora_meminfo_t *out);
int kinora_apply_cpu_profile(kinora_cpu_profile_t profile, bool low_battery_cap);
const char *kinora_profile_name(kinora_cpu_profile_t profile);

#endif /* KINORA_SYSFS_H */
