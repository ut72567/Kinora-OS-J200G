#define _POSIX_C_SOURCE 200809L
#include "../system/common/kinora_sysfs.h"
#include "../ui/libkinora-ui/include/kinora_ui.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void write_file_str(const char *path, const char *val) {
    FILE *f = fopen(path, "w");
    assert(f != NULL);
    fputs(val, f);
    fclose(f);
}

static void test_sysfs_mock(void) {
    char root[] = "/tmp/kinora-test-sysfs-XXXXXX";
    assert(mkdtemp(root) != NULL);

    char cmd[512];
    snprintf(cmd, sizeof(cmd),
             "mkdir -p %s/sys/class/power_supply/sm5703-fuelgauge "
             "%s/sys/devices/14800000.dsim/backlight/panel "
             "%s/proc",
             root, root, root);
    assert(system(cmd) == 0);

    char p[512];
    snprintf(p, sizeof(p), "%s/sys/class/power_supply/sm5703-fuelgauge/type", root);
    write_file_str(p, "Battery\n");
    snprintf(p, sizeof(p), "%s/sys/class/power_supply/sm5703-fuelgauge/status", root);
    write_file_str(p, "Charging\n");
    snprintf(p, sizeof(p), "%s/sys/class/power_supply/sm5703-fuelgauge/capacity", root);
    write_file_str(p, "78\n");
    snprintf(p, sizeof(p), "%s/sys/class/power_supply/sm5703-fuelgauge/voltage_now", root);
    write_file_str(p, "4120000\n");
    snprintf(p, sizeof(p), "%s/sys/class/power_supply/sm5703-fuelgauge/temp", root);
    write_file_str(p, "312\n");

    snprintf(p, sizeof(p), "%s/sys/devices/14800000.dsim/backlight/panel/max_brightness", root);
    write_file_str(p, "255\n");
    snprintf(p, sizeof(p), "%s/sys/devices/14800000.dsim/backlight/panel/brightness", root);
    write_file_str(p, "128\n");

    snprintf(p, sizeof(p), "%s/proc/meminfo", root);
    write_file_str(p, "MemTotal: 901120 kB\nMemAvailable: 700000 kB\nSwapTotal: 393216 kB\nSwapFree: 390000 kB\n");

    setenv("KINORA_SYSFS_ROOT", root, 1);

    kinora_battery_t bat;
    assert(kinora_read_battery(&bat) == 0);
    assert(bat.available && bat.telemetry_valid && bat.charging);
    assert(bat.capacity_pct == 78);
    assert(bat.voltage_uv == 4120000);
    assert(!bat.thermal_warning);

    kinora_backlight_t bl;
    assert(kinora_read_backlight(&bl) == 0);
    assert(bl.available && bl.max_brightness == 255);
    assert(kinora_set_backlight_pct(50) == 0);
    assert(kinora_read_backlight(&bl) == 0);
    assert(bl.brightness >= 127 && bl.brightness <= 128);

    kinora_meminfo_t mem;
    assert(kinora_read_meminfo(&mem) == 0);
    assert(mem.mem_total_kb == 901120);
    assert(mem.swap_total_kb == 393216);

    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    assert(system(cmd) == 0);
    unsetenv("KINORA_SYSFS_ROOT");
    printf("[PASS] test_sysfs_mock\n");
}

static void test_ui_damage_and_headless(void) {
    kinora_backend_t *b = kinora_backend_open(KINORA_BACKEND_HEADLESS);
    assert(b != NULL);
    assert(kinora_backend_active_kind(b) == KINORA_BACKEND_HEADLESS);

    kinora_surface_t *s = kinora_backend_surface(b);
    assert(s != NULL && s->width == 540 && s->height == 960);

    kinora_clear(s, KINORA_COL_BLACK);
    assert(kinora_backend_present(b) == 0);
    assert(!s->has_dirty);

    kinora_fill_rounded_rect(s, (kinora_rect_t){20, 40, 200, 80}, 10, KINORA_COL_CARD, KINORA_COL_CYAN);
    assert(s->has_dirty);
    assert(s->dirty.x == 20 && s->dirty.y == 40 && s->dirty.w == 200 && s->dirty.h == 80);

    kinora_draw_text(s, 30, 50, "Kinora", KINORA_COL_TEXT, 2);
    assert(kinora_backend_present(b) == 0);
    assert(!s->has_dirty);

    assert(kinora_backend_inject_event(b, (kinora_event_t){
        .type = KINORA_EVT_TOUCH_UP, .x = 100, .y = 70
    }) == 0);
    kinora_event_t evt;
    assert(kinora_backend_poll_event(b, &evt, 0) == 1);
    assert(evt.type == KINORA_EVT_TOUCH_UP && evt.x == 100 && evt.y == 70);

    const char *ppm = "/tmp/kinora-unit-test.ppm";
    assert(kinora_backend_dump_ppm(b, ppm) == 0);
    struct stat st;
    assert(stat(ppm, &st) == 0);
    assert(st.st_size > 540 * 960 * 3);
    unlink(ppm);

    kinora_backend_close(b);
    printf("[PASS] test_ui_damage_and_headless\n");
}

int main(void) {
    test_sysfs_mock();
    test_ui_damage_and_headless();
    printf("All Kinora-OS C unit tests passed.\n");
    return 0;
}
