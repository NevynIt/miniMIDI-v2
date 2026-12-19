// Standalone USB instrument on verified A. Host capture is the sample clock.
// USB data only. No path to an amplifier, mic or writable storage.
#include "tusb.h"
namespace live {
static bool enabled = false, failed = false;
static unsigned cursor = samples::Block;
static unsigned messages = 0, renderUs = 0, reads = 0, notes = 0, cold = 0;
static bool dirty = false;
static unsigned arrived, totalWait, longestWait, started;
void configure(unsigned rate) {
    if (usb::streaming) {
        print("ERR capture active\n");
        return;
    }
    auto &p = trial::player;
    p.midi(176, 120, 0);
    p.seed = 72343;
    p.streamKBps = rate;
    trial::maxRead = 0;
    totalWait = longestWait = started = arrived = 0;
    print("ok\n");
}
void start() {
    auto &p = trial::player;
    if (!trial::valid || enabled || !trial::sameCard()) {
        print("ERR inactive\n");
        return;
    }
    p.silence();
    p.cache.clear();
    p.seed = 72343;
    p.serial = 0;
    p.select(0);
    p.stats = {};
    p.limit = 6;
    p.streamKBps = 800;
    p.whole = true;
    p.lookahead = 4;
    card::burst = true;
    if (!trial::primeLive(p.limit * p.lookahead + 1)) {
        print("ERR attack\n");
        return;
    }
    trial::maxRead = 0;
    reads = card::reads;
    enabled = true;
    usb::start();
    print("live coverage=%u zones=%u rolling=%u\n", p.cache.startCount, p.index.head->zones,
          p.cache.count);
}
static void events() {
    auto &p = trial::player;
    uint8_t bytes[4];
    for (int i = 0; i < 16 && tud_midi_packet_read(bytes); i++) {
        auto status = bytes[1] & 0xf0;
        if (status == 0xb0 && bytes[2] == 91)
            p.wet = bytes[3] >= 64;
        else
            p.midi(bytes[1], bytes[2], bytes[3]);
        if (status == 0x90 && bytes[3]) {
            notes++;
            if (!arrived)
                arrived = time_us_32();
            for (auto &v : p.voices)
                if (v.z && v.id == p.serial && !v.pos && !p.cache.find(*v.z, 0)) {
                    cold++;
                    break;
                }
        }
        ++messages;
        dirty = true;
    }
}
void status() {
    auto &c = trial::player.stats;
    print("usb packets=%u bad=%u gap=%u render=%u midi=%u blocks=%u attacks=%u releases=%u clips=%u "
          "missing=%u sectors=%u errors=%u keys=%u cold=%u steals=%u dropped=%u gaps=%u kb=%u "
          "meanUs=%u maxUs=%u pageUs=%u\n",
          usb::packets, usb::bad, usb::maxGap, renderUs, messages, c.blocks, c.attacks, c.releases,
          c.clipped, c.missing, card::reads - reads, card::failures, notes, cold, c.steals, c.dropped,
          c.starved, trial::player.streamKBps, started ? totalWait / started : 0, longestWait,
          trial::maxRead);
}
void service() {
    if (!enabled)
        return;
    usb::service();
    events();
}
void work() {
    service();
    if (!dirty || failed || !enabled)
        return;
    if (trial::player.request()) {
        if (!trial::refill(true))
            failed = true;
    } else
        dirty = false;
}
void pull(int16_t *packet) {
    auto &p = trial::player;
    for (unsigned i = 0; i < 48; i++) {
        if (failed) {
            packet[2 * i] = packet[2 * i + 1] = 0;
            continue;
        }
        if (cursor == samples::Block) {
            auto t = time_us_32();
            if (arrived) {
                unsigned wait = t - arrived;
                arrived = 0;
                totalWait += wait;
                longestWait = std::max(longestWait, wait);
                ++started;
            }
            p.tick();
            cursor = 0;
            dirty = true;
            renderUs = std::max(renderUs, unsigned(time_us_32() - t));
        }
        packet[2 * i] = p.left[cursor];
        packet[2 * i + 1] = p.right[cursor++];
    }
}
} // namespace live
