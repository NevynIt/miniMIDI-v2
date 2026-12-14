/* Private link fixture: no audio support, no trace read command, no grant. */
#include "ep0obs_native.h"

#include "pico/stdlib.h"
#include "tusb.h"

static const tusb_desc_device_t device = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200, .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0xcafe, .idProduct = 0x40f9, .bcdDevice = 0x0001,
    .bNumConfigurations = 1
};

static const uint8_t report[] = { TUD_HID_REPORT_DESC_MOUSE() };
enum { CONFIG_LEN = TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN };
static const uint8_t config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, CONFIG_LEN, 0, 100),
    TUD_HID_DESCRIPTOR(0, 0, HID_ITF_PROTOCOL_NONE, sizeof report, 0x82, 8, 10)
};

const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t *)&device; }
const uint8_t *tud_descriptor_configuration_cb(uint8_t index) { return index == 0 ? config : NULL; }
const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)index; (void)langid;
    return NULL; /* All string indices are zero. */
}
const uint8_t *tud_hid_descriptor_report_cb(uint8_t instance) { return instance == 0 ? report : NULL; }
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t id, hid_report_type_t type,
                               uint8_t *buffer, uint16_t len)
{
    (void)instance; (void)id; (void)type; (void)buffer; (void)len;
    return 0;
}
void tud_hid_set_report_cb(uint8_t instance, uint8_t id, hid_report_type_t type,
                           const uint8_t *buffer, uint16_t len)
{
    (void)instance; (void)id; (void)type; (void)buffer; (void)len;
}
bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage, const tusb_control_request_t *request)
{
    if (rhport != 0 || !ep0obs_exact(request)) return false;
    if (stage == CONTROL_STAGE_SETUP) return tud_mounted() && tud_control_status(rhport, request);
    return stage == CONTROL_STAGE_ACK;
}

int main(void)
{
    const tusb_rhport_init_t init = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL};
    if (!tusb_init(0, &init)) return 1;
    for (;;) {
        tud_task_ext(0, false);
        ep0obs_native_tick();
        tight_loop_contents();
    }
}
