#pragma once
static void sense() {
    // Weak pulls only. The hub's data pair is observed with pull-downs only.
    constexpr unsigned pins[] = {2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 16, 17, 18, 19, 20, 21, 26, 28};
    for (auto pin : pins) {
        gpio_init(pin);
        gpio_set_pulls(pin, pin == 13, pin != 13);
    }
    for (int stage = 0; stage < 3; ++stage) {
        if (stage)
            for (auto pin : pins) {
                if (pin == 16 || pin == 17 || pin == 13 || pin == 20 || pin == 21 || pin == 26 || pin == 28)
                    continue;
                gpio_set_pulls(pin, stage == 1, stage == 2);
            }
        sleep_ms(24);
        char buf[128];
        unsigned a = gpio_get_all(), fl = 0;
        for (int i = 0; i < 1000; i++)
            fl |= a ^ gpio_get_all();
        snprintf(buf, sizeof buf, "sense stage=%d in=%08lx oe=%08lx changes=%08lx", stage, (unsigned long)a,
                 (unsigned long)sio_hw->gpio_oe, (unsigned long)fl);
        reply(buf);
    }
    reply("END");
}
