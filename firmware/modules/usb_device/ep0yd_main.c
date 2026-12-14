/* YD-only private link fixture. No audio, grant or trace read command. */
#include "ep0obs_native.h"

#include "hardware/structs/rosc.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "tusb.h"

static const tusb_desc_device_t device = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200, .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0xcafe, .idProduct = 0x40f9, .bcdDevice = 0x0002,
    .iProduct = 1, .iSerialNumber = 2,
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
static const char product[] = "MiniMIDI V2 EP0 Observe YD v1";
static char serial[PICO_UNIQUE_BOARD_ID_SIZE_BYTES * 2 + 1];
_Static_assert(sizeof serial == 17 && sizeof product <= 32, "private USB identity lengths");

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    static uint16_t desc[32]; /* EP0 owner only; status/device protocol unchanged. */
    if (index == 0) {
        desc[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4);
        desc[1] = 0x0409;
        return desc;
    }
    if (langid != 0x0409 || index > 2) return NULL;
    const char *s = index == 1 ? product : serial;
    size_t n = 0;
    while (n < 31 && s[n]) {
        desc[n + 1] = (uint8_t)s[n];
        ++n;
    }
    desc[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 + 2 * n));
    return desc;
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

/* Single boot publication in SRAM. Independent of board ID and USB requests.
   Statistical corroboration only, NOT a security RNG or guaranteed uniqueness. */
static volatile uint64_t ep0obs_yd_boot_cookie;
enum { COOKIE_BITS = 64, COOKIE_MAX_PAIRS = 1024 };

static bool publish_boot_cookie(void)
{
    const uint32_t ready = ROSC_STATUS_ENABLED_BITS | ROSC_STATUS_STABLE_BITS;
    if ((rosc_hw->status & ready) != ready) return false;
    unsigned width = 0, ones = 0;
    uint64_t candidate = 0;
    for (unsigned pair = 0; pair < COOKIE_MAX_PAIRS && width < COOKIE_BITS; ++pair) {
        busy_wait_at_least_cycles(173u + (pair & 63u));
        const uint32_t a = rosc_hw->randombit & 1u;
        busy_wait_at_least_cycles(269u + (pair & 31u));
        const uint32_t b = rosc_hw->randombit & 1u;
        if (a == b) continue;
        candidate = (candidate << 1) | a;
        ones += a;
        ++width;
    }
    /* Reject incomplete/skewed streams and identical 32-bit halves.
       This is a health gate, not a min-entropy estimate. No fallback token. */
    if ((rosc_hw->status & ready) != ready || width != COOKIE_BITS || ones < 16 || ones > 48 ||
        (uint32_t)candidate == (uint32_t)(candidate >> 32)) return false;
    ep0obs_yd_boot_cookie = candidate;
    return true;
}

int main(void)
{
    if (!publish_boot_cookie()) return 1; /* No USB init, no retry. */
    pico_get_unique_board_id_string(serial, sizeof serial);
    const tusb_rhport_init_t init = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL};
    if (!tusb_init(0, &init)) return 1;
    for (;;) {
        tud_task_ext(0, false);
        ep0obs_native_tick();
        tight_loop_contents();
    }
}
