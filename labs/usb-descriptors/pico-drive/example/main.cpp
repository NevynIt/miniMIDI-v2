#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "tusb.h"
#include <cstring>

extern void pico_drive_mount();
extern "C" {
void tud_mount_cb() {
    pico_drive_mount();
}
const uint8_t* tud_descriptor_device_cb() {
    // Development identity only. Match changes in start.html.
    static const uint8_t device[] = {18, 1, 0, 2, 239, 2, 1, 64, 0xfe, 0xca, 0x57, 0x40, 0, 1, 1, 2, 3, 1};
    return device;
}
const uint8_t* tud_descriptor_configuration_cb(uint8_t) {
    static const uint8_t config[] = {
        TUD_CONFIG_DESCRIPTOR(1, 3, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_MSC_DESC_LEN, 0, 100),
        TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 2, 0x82, 64), TUD_MSC_DESCRIPTOR(2, 0, 3, 0x83, 64)};
    return config;
}
const uint16_t* tud_descriptor_string_cb(uint8_t id, uint16_t) {
    static uint16_t result[32];
    if (!id) {
        result[0] = 0x304;
        result[1] = 0x409;
        return result;
    }
    if (id > 3)
        return nullptr;
    char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
    pico_get_unique_board_id_string(serial, sizeof serial);
    const char* text = id == 1 ? "miniMIDI" : id == 2 ? "Pico Lab" : serial;
    auto length = strlen(text);
    result[0] = 0x302 + 2 * length;
    for (unsigned i = 0; i < length; ++i)
        result[1 + i] = text[i];
    return result;
}
}

int main() {
#ifdef PICO_DEFAULT_LED_PIN
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
#endif
    tusb_init();
    for (;;) {
        tud_task();
        // Substitute your own bounded lab commands here.
        while (tud_cdc_available()) {
            int c = tud_cdc_read_char();
            if (c != '0' && c != '1')
                continue;
#ifdef PICO_DEFAULT_LED_PIN
            gpio_put(PICO_DEFAULT_LED_PIN, c == '1');
#endif
            tud_cdc_write_char(c);
            tud_cdc_write_flush();
        }
    }
}
