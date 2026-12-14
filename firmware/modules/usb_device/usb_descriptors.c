#include "pico/unique_id.h"
#include "tusb.h"

enum { ITF_CDC, ITF_CDC_DATA, ITF_MIDI_CONTROL, ITF_MIDI_STREAMING, ITF_COUNT };
enum { STR_LANG, STR_MANUFACTURER, STR_PRODUCT, STR_SERIAL, STR_CDC, STR_MUSIC, STR_COUNT };
enum { EP_CDC_NOTIFY = 0x81, EP_CDC_OUT = 0x02, EP_CDC_IN = 0x82,
       EP_MIDI_OUT = 0x03, EP_MIDI_IN = 0x83, BULK_SIZE = 64 };
enum { CONFIG_LEN = TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_MIDI_DESC_LEN };

static const tusb_desc_device_t device_descriptor = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = MM1_USB_VID,
    .idProduct = MM1_USB_PID,
    .bcdDevice = MM1_USB_BCD_DEVICE,
    .iManufacturer = STR_MANUFACTURER,
    .iProduct = STR_PRODUCT,
    .iSerialNumber = STR_SERIAL,
    .bNumConfigurations = 1
};

static const uint8_t configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_COUNT, 0, CONFIG_LEN, 0, 100),
    TUD_CDC_DESCRIPTOR(ITF_CDC, STR_CDC, EP_CDC_NOTIFY, 8,
                       EP_CDC_OUT, EP_CDC_IN, BULK_SIZE),
    TUD_MIDI_DESCRIPTOR(ITF_MIDI_CONTROL, STR_MUSIC, EP_MIDI_OUT, EP_MIDI_IN, BULK_SIZE)
};

_Static_assert(sizeof(configuration) == CONFIG_LEN, "USB descriptor length mismatch");

const uint8_t *tud_descriptor_device_cb(void)
{
    return (const uint8_t *)&device_descriptor;
}

const uint8_t *tud_descriptor_configuration_cb(uint8_t index)
{
    return index == 0 ? configuration : NULL;
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;
    static uint16_t descriptor[64];
    if (index == STR_LANG) {
        descriptor[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4u);
        descriptor[1] = 0x0409;
        return descriptor;
    }
    if (index >= STR_COUNT) return NULL;
    const char *s;
    char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
    switch (index) {
    case STR_MANUFACTURER: s = "miniMIDI"; break;
    case STR_PRODUCT: s = MM1_USB_PRODUCT; break;
    case STR_SERIAL:
        pico_get_unique_board_id_string(serial, sizeof(serial));
        s = serial;
        break;
    case STR_CDC: s = "Diagnostics"; break;
    case STR_MUSIC: s = "Music"; break;
    default: return NULL;
    }
    unsigned n = 0;
    while (n < 63 && s[n]) {
        uint8_t c = (uint8_t)s[n];
        if (index == STR_SERIAL && c >= 'a' && c <= 'f')
            c = (uint8_t)(c - 'a' + 'A');
        descriptor[n + 1] = c;
        ++n;
    }
    descriptor[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2u * n + 2u));
    return descriptor;
}
