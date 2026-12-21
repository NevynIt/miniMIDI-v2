#pragma once
// Slow, one-writer continuity check. Use only with all four targets confirmed idle.
// Distinct senders are fixed to physical IDs. Delta is incapable of driving a line.
#include "pico/stdlib.h"
#include <stdio.h>
#include <string.h>
#define LINK_MASK 0x37cu
static uint32_t armed, started;
static unsigned driven;

static void net_release(void) {
    if (driven)
        gpio_set_dir(driven, false);
    driven = 0;
}
static void net_stop(void) {
    net_release();
    if (armed) {
        for (unsigned pin = 2; pin <= 9; pin++)
            if (LINK_MASK & (1u << pin))
                gpio_pull_down(pin);
    }
    armed = 0;
}
static void net_tick(void) {
    if (driven && time_us_32() - started >= 160000)
        net_release();
    if (armed && time_us_32() - armed >= 900000)
        net_stop();
}
static bool net_cmd(const char *uid, const char *s, char *buf, unsigned cap) {
    if (strncmp(s, "net ", 4))
        return false;
    const char *op = s + 4;
    if (!strcmp(op, "arm")) {
        net_stop();
        for (unsigned pin = 2; pin <= 9; pin++)
            if (LINK_MASK & (1u << pin)) {
                gpio_init(pin);
                gpio_set_drive_strength(pin, GPIO_DRIVE_STRENGTH_2MA);
                gpio_set_pulls(pin, pin <= 3, pin >= 4);
            }
        armed = time_us_32();
    } else if (!strcmp(op, "off"))
        net_stop();
    else if (!strcmp(op, "float"))
        net_release();
    else if (strcmp(op, "read")) {
        unsigned pin = (unsigned)(op[0] - '0');
        bool alpha =
            !strcmp(uid, "A1257247063E2178") && (pin == 2 || pin == 3 || pin == 4 || pin == 8 || pin == 9);
        bool bravo = !strcmp(uid, "50447350B0AA9A1C") && pin == 6;
        bool charlie = !strcmp(uid, "50447350C057631C") && pin == 5;
        if (!armed || driven || time_us_32() - armed > 600000 || !op[0] || op[1] ||
            !(alpha || bravo || charlie)) {
            net_stop();
            snprintf(buf, cap, "DENIED\n");
            return true;
        }
        bool v = pin >= 4; // SDA and SCL only ever sink
        if (gpio_get(pin) == v) {
            net_stop();
            snprintf(buf, cap, "BUSY\n");
            return true;
        }
        gpio_put(pin, v);
        driven = pin;
        started = time_us_32();
        gpio_set_dir(pin, true);
        busy_wait_us_32(10);
        if (gpio_get(pin) != v) {
            net_stop();
            snprintf(buf, cap, "CONFLICT\n");
            return true;
        }
    }
    snprintf(buf, cap, "NET armed=%u pin=%u oe=%03x bits=%03x\n", armed != 0, driven,
             (unsigned)(sio_hw->gpio_oe & LINK_MASK), (unsigned)(gpio_get_all() & LINK_MASK));
    return true;
}
