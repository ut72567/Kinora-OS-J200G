#define _POSIX_C_SOURCE 200809L
#include "kinora_sysfs.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

const char *kinora_sysfs_root(void) {
    const char *env = getenv("KINORA_SYSFS_ROOT");
    return (env && env[0]) ? env : "";
}

const char *kinora_run_dir(void) {
    const char *env = getenv("KINORA_RUN_DIR");
    return (env && env[0]) ? env : "/run/kinora";
}

int kinora_join_path(char *dst, size_t dst_sz, const char *root, const char *rel) {
    if (!dst || dst_sz == 0 || !rel) return -1;
    if (!root || root[0] == '\0') {
        int n = snprintf(dst, dst_sz, "%s", rel);
        return (n < 0 || (size_t)n >= dst_sz) ? -1 : 0;
    }
    size_t rlen = strlen(root);
    while (rlen > 0 && root[rlen - 1] == '/') rlen--;
    while (*rel == '/') rel++;
    int n = snprintf(dst, dst_sz, "%.*s/%s", (int)rlen, root, rel);
    return (n < 0 || (size_t)n >= dst_sz) ? -1 : 0;
}

int kinora_read_str(const char *path, char *buf, size_t buf_sz) {
    if (!path || !buf || buf_sz == 0) return -1;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    ssize_t n = read(fd, buf, buf_sz - 1);
    close(fd);
    if (n < 0) return -1;
    buf[n] = '\0';
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' || buf[n - 1] == ' ')) {
        buf[--n] = '\0';
    }
    return 0;
}

int kinora_read_i64(const char *path, int64_t *out) {
    char buf[64];
    if (!out || kinora_read_str(path, buf, sizeof(buf)) != 0) return -1;
    errno = 0;
    char *end = NULL;
    long long v = strtoll(buf, &end, 10);
    if (errno != 0 || end == buf || *end != '\0') return -1;
    *out = (int64_t)v;
    return 0;
}

int kinora_write_str(const char *path, const char *val) {
    if (!path || !val) return -1;
    int fd = open(path, O_WRONLY | O_TRUNC);
    if (fd < 0) return -1;
    size_t len = strlen(val);
    ssize_t n = write(fd, val, len);
    int saved = errno;
    close(fd);
    errno = saved;
    return (n == (ssize_t)len) ? 0 : -1;
}

int kinora_read_battery(kinora_battery_t *out) {
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->capacity_pct = -1;
    out->temp_deci_c = -1000;
    snprintf(out->status, sizeof(out->status), "Unknown");

    char ps_dir[256];
    if (kinora_join_path(ps_dir, sizeof(ps_dir), kinora_sysfs_root(), "sys/class/power_supply") != 0) {
        return -1;
    }

    DIR *d = opendir(ps_dir);
    if (!d) return -1;

    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.') continue;
        char type_path[512], type_val[32];
        if (snprintf(type_path, sizeof(type_path), "%s/%s/type", ps_dir, de->d_name) >= (int)sizeof(type_path))
            continue;
        if (kinora_read_str(type_path, type_val, sizeof(type_val)) != 0) continue;
        if (strcmp(type_val, "Battery") != 0) continue;

        out->available = true;
        snprintf(out->supply_name, sizeof(out->supply_name), "%.63s", de->d_name);

        char field_path[512];
        int64_t v = 0;
        if (snprintf(field_path, sizeof(field_path), "%s/%s/status", ps_dir, de->d_name) < (int)sizeof(field_path)) {
            kinora_read_str(field_path, out->status, sizeof(out->status));
        }
        if (snprintf(field_path, sizeof(field_path), "%s/%s/capacity", ps_dir, de->d_name) < (int)sizeof(field_path) &&
            kinora_read_i64(field_path, &v) == 0) {
            out->capacity_pct = (int)v;
        }
        if (snprintf(field_path, sizeof(field_path), "%s/%s/voltage_now", ps_dir, de->d_name) < (int)sizeof(field_path) &&
            kinora_read_i64(field_path, &v) == 0) {
            out->voltage_uv = v;
        }
        if (snprintf(field_path, sizeof(field_path), "%s/%s/current_now", ps_dir, de->d_name) < (int)sizeof(field_path) &&
            kinora_read_i64(field_path, &v) == 0) {
            out->current_ua = v;
        }
        if (snprintf(field_path, sizeof(field_path), "%s/%s/temp", ps_dir, de->d_name) < (int)sizeof(field_path) &&
            kinora_read_i64(field_path, &v) == 0) {
            out->temp_deci_c = (int)v;
        }

        out->charging = (strcmp(out->status, "Charging") == 0);
        out->telemetry_valid = (out->capacity_pct >= 0 && out->capacity_pct <= 100 && out->voltage_uv > 2500000);
        out->low_battery = (out->capacity_pct >= 0 && out->capacity_pct <= 15 && !out->charging);
        out->thermal_warning = (out->temp_deci_c >= 450);
        break;
    }
    closedir(d);
    return out->available ? 0 : -1;
}

static int probe_backlight_dir(const char *dir_path, kinora_backlight_t *out) {
    char b_path[512], m_path[512];
    int64_t cur = 0, max_v = 0;
    if (snprintf(b_path, sizeof(b_path), "%s/brightness", dir_path) >= (int)sizeof(b_path)) return -1;
    if (snprintf(m_path, sizeof(m_path), "%s/max_brightness", dir_path) >= (int)sizeof(m_path)) return -1;
    if (kinora_read_i64(b_path, &cur) != 0 || kinora_read_i64(m_path, &max_v) != 0 || max_v <= 0) {
        return -1;
    }
    out->available = true;
    snprintf(out->path, sizeof(out->path), "%s", dir_path);
    out->brightness = (int)cur;
    out->max_brightness = (int)max_v;
    out->percent = (int)((cur * 100 + (max_v / 2)) / max_v);
    if (out->percent < 0) out->percent = 0;
    if (out->percent > 100) out->percent = 100;
    return 0;
}

int kinora_read_backlight(kinora_backlight_t *out) {
    if (!out) return -1;
    memset(out, 0, sizeof(*out));

    /* Prefer Samsung Exynos 3475 DSIM panel path first */
    char dsim_path[256];
    if (kinora_join_path(dsim_path, sizeof(dsim_path), kinora_sysfs_root(),
                         "sys/devices/14800000.dsim/backlight/panel") == 0) {
        if (probe_backlight_dir(dsim_path, out) == 0) return 0;
    }

    char bl_root[256];
    if (kinora_join_path(bl_root, sizeof(bl_root), kinora_sysfs_root(), "sys/class/backlight") != 0) {
        return -1;
    }
    DIR *d = opendir(bl_root);
    if (!d) return -1;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.') continue;
        char cand[512];
        if (snprintf(cand, sizeof(cand), "%s/%s", bl_root, de->d_name) >= (int)sizeof(cand)) continue;
        if (probe_backlight_dir(cand, out) == 0) {
            closedir(d);
            return 0;
        }
    }
    closedir(d);
    return -1;
}

int kinora_set_backlight_pct(int pct) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    kinora_backlight_t bl;
    if (kinora_read_backlight(&bl) != 0) return -1;
    int raw = (pct * bl.max_brightness + 50) / 100;
    if (pct > 0 && raw == 0) raw = 1;
    char b_path[512], val[32];
    if (snprintf(b_path, sizeof(b_path), "%s/brightness", bl.path) >= (int)sizeof(b_path)) return -1;
    snprintf(val, sizeof(val), "%d", raw);
    return kinora_write_str(b_path, val);
}

int kinora_read_meminfo(kinora_meminfo_t *out) {
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    char path[256];
    if (kinora_join_path(path, sizeof(path), kinora_sysfs_root(), "proc/meminfo") != 0) return -1;
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char key[64];
    unsigned long long val = 0;
    char unit[32];
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "%63[^:]: %llu %31s", key, &val, unit) >= 2) {
            if (strcmp(key, "MemTotal") == 0) out->mem_total_kb = (uint64_t)val;
            else if (strcmp(key, "MemAvailable") == 0) out->mem_available_kb = (uint64_t)val;
            else if (strcmp(key, "SwapTotal") == 0) out->swap_total_kb = (uint64_t)val;
            else if (strcmp(key, "SwapFree") == 0) out->swap_free_kb = (uint64_t)val;
        }
    }
    fclose(f);
    return 0;
}

const char *kinora_profile_name(kinora_cpu_profile_t profile) {
    switch (profile) {
        case KINORA_PROFILE_POWERSAVE: return "powersave";
        case KINORA_PROFILE_PERFORMANCE: return "performance";
        case KINORA_PROFILE_BALANCED:
        default: return "balanced";
    }
}

int kinora_apply_cpu_profile(kinora_cpu_profile_t profile, bool low_battery_cap) {
    const char *gov = "ondemand";
    const char *max_freq = "1300000";
    if (profile == KINORA_PROFILE_POWERSAVE || low_battery_cap) {
        gov = "powersave";
        max_freq = "1008000";
    } else if (profile == KINORA_PROFILE_PERFORMANCE) {
        gov = "performance";
        max_freq = "1300000";
    }

    int applied = 0;
    for (int cpu = 0; cpu < 4; cpu++) {
        char rel[128], full[256];
        snprintf(rel, sizeof(rel), "sys/devices/system/cpu/cpu%d/cpufreq/scaling_governor", cpu);
        if (kinora_join_path(full, sizeof(full), kinora_sysfs_root(), rel) == 0) {
            if (kinora_write_str(full, gov) == 0) applied++;
        }
        snprintf(rel, sizeof(rel), "sys/devices/system/cpu/cpu%d/cpufreq/scaling_max_freq", cpu);
        if (kinora_join_path(full, sizeof(full), kinora_sysfs_root(), rel) == 0) {
            kinora_write_str(full, max_freq);
        }
    }
    return applied > 0 ? 0 : -1;
}
