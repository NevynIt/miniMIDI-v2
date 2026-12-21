// Run the SDK's actual TinyUSB device, CDC, MIDI, MSC and UAC2 class
// drivers on the host. Only the device controller is a memory model.
#define MM_INCLUDE_DESCRIPTORS
#include "profile.h"
#include "solo_desc.hpp"
#include "solo.hpp"
#include "tusb.h"
#include "device/dcd.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <cstring>

extern void pico_drive_mount();
namespace {
bool mini;
unsigned opened[256];
struct Xfer {
    uint8_t* p;
    unsigned n;
    bool active;
};
Xfer pending[256];
r88::Solo unit;
unsigned frames;
void poll() {
    tud_task_ext(0, false);
}
void done(unsigned ep, unsigned n) {
    auto& p = pending[ep];
    assert(p.active && n <= p.n);
    p.active = false;
    dcd_event_xfer_complete(0, ep, n, XFER_RESULT_SUCCESS, false);
    poll();
}
std::vector<uint8_t> setup(uint8_t kind, uint8_t op, uint16_t value, uint16_t index, uint16_t n) {
    uint8_t bytes[] = {kind,           op,
                       uint8_t(value), uint8_t(value >> 8),
                       uint8_t(index), uint8_t(index >> 8),
                       uint8_t(n),     uint8_t(n >> 8)};
    dcd_event_setup_received(0, bytes, false);
    poll();
    std::vector<uint8_t> result;
    for (int count = 0; count < 20; ++count) {
        auto ep = pending[128].active ? 128u : 0u;
        auto& p = pending[ep];
        assert(p.active);
        bool status = p.n == 0;
        if (!status)
            result.insert(result.end(), p.p, p.p + p.n);
        done(ep, p.n);
        if (status)
            return result;
    }
    assert(false);
    return {};
}
} // namespace
namespace r88 {
bool solo() {
    return mini;
}
} // namespace r88
extern "C" {
unsigned r88_audio_len() {
    return mini ? 118 : MM_AUDIO_LEN;
}
uint32_t tusb_time_millis_api() {
    return 0;
}
bool dcd_init(uint8_t, tusb_rhport_init_t const*) {
    return true;
}
bool dcd_deinit(uint8_t) {
    return true;
}
void dcd_int_handler(uint8_t) {}
void dcd_int_enable(uint8_t) {}
void dcd_int_disable(uint8_t) {}
void dcd_set_address(uint8_t, uint8_t) {}
void dcd_remote_wakeup(uint8_t) {}
void dcd_connect(uint8_t) {}
void dcd_disconnect(uint8_t) {}
void dcd_sof_enable(uint8_t, bool) {}
bool dcd_edpt_open(uint8_t, const tusb_desc_endpoint_t* ep) {
    unsigned addr = ep->bEndpointAddress;
    assert(!opened[addr]);
    opened[addr] = ep->wMaxPacketSize;
    return true;
}
void dcd_edpt_close_all(uint8_t) {}
void dcd_edpt_clear_stall(uint8_t, uint8_t) {}
void dcd_edpt_stall(uint8_t, uint8_t ep) {
    fprintf(stderr, "Unexpected stall %x\n", ep);
    assert(false);
}
bool dcd_edpt_iso_alloc(uint8_t, uint8_t addr, uint16_t size) {
    assert(!opened[addr]);
    opened[addr] = size;
    return true;
}
bool dcd_edpt_iso_activate(uint8_t, const tusb_desc_endpoint_t* ep) {
    return opened[ep->bEndpointAddress] == ep->wMaxPacketSize;
}
bool dcd_edpt_xfer(uint8_t, uint8_t ep, uint8_t* buf, uint16_t n) {
    assert(!pending[ep].active);
    pending[ep] = {buf, n, true};
    return true;
}
uint8_t const* tud_descriptor_device_cb() {
    return mini ? solo_usb::device : device_bytes;
}
uint8_t const* tud_descriptor_configuration_cb(uint8_t) {
    return mini ? solo_usb::config : desc_fs_configuration;
}
uint16_t const* tud_descriptor_string_cb(uint8_t, uint16_t) {
    return nullptr;
}
void tud_mount_cb() {
    pico_drive_mount();
}
void tud_cdc_line_state_cb(uint8_t, bool dtr, bool) {
    if (!dtr)
        unit.disconnect(false);
}
bool tud_audio_set_itf_close_EP_cb(uint8_t, tusb_control_request_t const*) {
    pending[129] = {};
    return true;
}
bool tud_audio_tx_done_pre_load_cb(uint8_t, uint8_t, uint8_t, uint8_t) {
    int16_t block[48];
    unit.player.render(block);
    frames += 48;
    return tud_audio_write(block, 96) == 96;
}
bool tud_audio_get_req_entity_cb(uint8_t port, tusb_control_request_t const* request) {
    uint32_t rate = 48000;
    return tud_audio_buffer_and_schedule_control_xfer(port, request, &rate, 4);
}
void tud_audio_feedback_params_cb(uint8_t, uint8_t, audio_feedback_params_t* p) {
    p->sample_freq = 48000;
    p->method = AUDIO_FEEDBACK_METHOD_DISABLED;
}
}

void disk(const char* path) {
    uint32_t n = 0;
    uint16_t size = 0;
    tud_msc_capacity_cb(0, &n, &size);
    assert(n == (mini ? 768 : 3840) && size == 512);
    assert(!tud_msc_is_writable_cb(0));
    uint8_t sector[512]{}, ref[512];
    assert(tud_msc_write10_cb(0, 4, 0, sector, 512) < 0);
    auto* f = fopen(path, "rb");
    assert(f);
    for (unsigned i = 0; i < n; ++i) {
        assert(fread(ref, 1, 512, f) == 512);
        assert(tud_msc_read10_cb(0, i, 0, sector, 111) == 111);
        assert(tud_msc_read10_cb(0, i, 111, sector + 111, 401) == 401);
        assert(memcmp(ref, sector, 512) == 0);
    }
    assert(fgetc(f) == EOF);
    fclose(f);
    assert(tud_msc_read10_cb(0, n, 0, sector, 4) < 0);
    assert(tud_msc_start_stop_cb(0, 0, false, true));
    assert(!tud_msc_test_unit_ready_cb(0));
    assert(tud_msc_start_stop_cb(0, 0, true, true));
}

int main(int argc, char** argv) {
    assert(argc == 3);
    mini = !strcmp(argv[1], "solo");
    assert(tusb_init());
    dcd_event_bus_reset(0, TUSB_SPEED_FULL, false);
    poll();
    auto device = setup(128, 6, 0x100, 0, 18);
    assert(device.size() == 18 && device[10] == (mini ? 0x88 : 0x52));
    auto cfg = setup(128, 6, 0x200, 0, 512);
    assert(cfg.size() == (mini ? sizeof solo_usb::config : sizeof desc_fs_configuration));
    assert(!memcmp(cfg.data(), tud_descriptor_configuration_cb(0), cfg.size()));
    setup(0, 9, 1, 0, 0);
    assert(tud_mounted());
    int count = std::count_if(opened, opened + 256, [](unsigned n) { return n != 0; });
    assert(count == (mini ? 7 : 10) && opened[129] == (mini ? 96 : 196));
    assert(opened[5] == 64 && opened[4] == 64 && opened[6] == 64 && opened[134] == 64);
    assert(opened[2] == (mini ? 0 : 196) && opened[130] == (mini ? 0 : 4) && opened[133] == (mini ? 0 : 64));
    auto rate = setup(0xa1, 1, 256, 256, 4);
    assert(rate.size() == 4 && rate[0] == 128 && rate[1] == 187);
    disk(argv[2]);
    printf("%s descriptor bytes=%zu endpoint directions=%d drive+write protection OK\n", argv[1], cfg.size(),
           count);
    if (!mini)
        return 0;
    setup(0x21, 0x22, 1, 2, 0);
    assert(tud_cdc_connected());
    auto cmd = "return 21*2\n";
    assert(pending[4].active);
    memcpy(pending[4].p, cmd, strlen(cmd));
    done(4, strlen(cmd));
    char text[64]{};
    auto len = tud_cdc_read(text, 63);
    assert(len == strlen(cmd));
    assert(unit.submit(text));
    unit.worker();
    assert(!strcmp(unit.collect(), "42"));
    assert(tud_cdc_write_str("42\n") == 3);
    tud_cdc_write_flush();
    assert(pending[132].active && !memcmp(pending[132].p, "42\n", 3));
    done(132, 3);
    for (int pass = 0; pass < 2; pass++) {
        setup(1, 11, 1, 1, 0);
        uint8_t note[4] = {9, 144, 60, 101}, packet[4];
        assert(pending[5].active);
        memcpy(pending[5].p, note, 4);
        done(5, 4);
        assert(tud_midi_packet_read(packet) && unit.player.packet(packet));
        unsigned nonzero = 0;
        for (int i = 0; i < 200; ++i) {
            if (i == 32)
                setup(0x21, 0x22, 0, 2, 0);
            if (i == 86)
                setup(0x21, 0x22, 1, 2, 0);
            auto& in = pending[129];
            assert(in.active && in.n == 96);
            if (i > 10 && std::any_of(in.p, in.p + 96, [](uint8_t b) { return b != 0; }))
                ++nonzero;
            done(129, 96);
        }
        assert(nonzero == 189);
        setup(1, 11, 0, 1, 0);
        assert(!pending[129].active);
        unit.disconnect(true);
    }
    printf("2 starts, 400 mono packets, 2 CDC drops, %u generated frames including primes\n", frames);
    unit.shell.close();
}
