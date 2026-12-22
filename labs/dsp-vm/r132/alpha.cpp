// Silent Alpha diagnostic. The volume is installed separately, never embedded.
// Only an explicit "run" or "scan" may execute a verified native guest.
#include "reader.hpp"
#include "concert.hpp"
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "pico/unique_id.h"
#include "hardware/watchdog.h"
#include <new>
#include <cstdio>

namespace r35 {
alignas(1024) uint8_t arena[Pages * Page];
}
using namespace atlas;
extern "C" bool atlas_mount(const uint8_t *, unsigned);
namespace {
Concert c;
Reader media;
bool opened = false;
constexpr auto Base = 0x10200000u;
} // namespace
extern "C" {
// The CPU test calls these same symbols in the linked Alpha ELF. No board
// calls, wall clock, host callbacks or embedded fixed graph in this path.
__attribute__((noinline)) unsigned atlas_open() {
    opened = false;
    new (&c) Concert{};
    new (&media) Reader{};
    const auto *image = reinterpret_cast<const uint8_t *>(Base);
    if (!same(image, volumeBytes, volumeHash))
        return unsigned(Status::Integrity);
    if (!atlas_mount(image, volumeBytes))
        return unsigned(Status::Absent);
    auto rc = c.start(media);
    opened = rc == Status::Ok;
    return unsigned(rc);
}
__attribute__((noinline)) unsigned atlas_prepare(unsigned k) {
    if (!opened || k >= Blocks)
        return unsigned(Status::Absent);
    return unsigned(c.prepare(media, k));
}
__attribute__((noinline)) const int16_t *atlas_audio(unsigned k) {
    if (!opened || k >= Blocks)
        return nullptr;
    c.audio(k);
    return c.pcm;
}
__attribute__((noinline)) const int16_t *atlas_scan(unsigned id, unsigned block) {
    if (!opened || id >= Programs || block >= 8)
        return nullptr;
    auto &p = c.player;
    auto &b = p.bank;
    if (!block) {
        if (!id)
            b.commit(0);
        else if (b.request(id, 0) != Status::Ok || b.service(media) != Status::Ok || !b.commit(0))
            return nullptr;
        if (!p.note(62, 96))
            return nullptr;
    }
    int32_t sum[Frames]{};
    p.render(sum, Frames);
    for (unsigned i = 0; i < Frames; i++)
        c.pcm[i] = int16_t(sum[i]);
    if (block == 7) {
        p.panic();
        b.muted = false;
    }
    return c.pcm;
}
}

namespace {
bool running = false;
unsigned tick = 0, worstSetup = 0, worstRender = 0, worstBoth = 0, late = 0, misses = 0;
uint32_t due = 0;
struct Mark {
    unsigned tick, setup, render;
};
Mark marks[] = {{2100}, {2250}, {2950}, {3000}, {3460}, {3500}};
void stop() {
    c.player.panic();
    running = opened = false;
}
void report() {
    auto &p = c.player;
    auto &b = p.bank;
    printf("hash=%08x peak=%u voices=%u gaps=%u drops=%u flips=%u loads=%u hits=%u links=%u eject=%u\n",
           c.hash, c.peak, p.peak, c.gaps, p.drops, b.swaps, b.loads, b.hits, b.links, b.evictions);
    printf("max_us setup=%u audio=%u total=%u deadline=%u render_miss=%u\n", worstSetup, worstRender,
           worstBoth, late, misses);
    for (auto m : marks)
        printf("tick=%u setup_us=%u audio_us=%u\n", m.tick, m.setup, m.render);
    stop();
}
void step() {
    auto t = time_us_32();
    if (int32_t(t - due) < 0)
        return;
    auto rc = atlas_prepare(tick);
    auto ready = time_us_32();
    atlas_audio(tick);
    auto end = time_us_32();
    if (ready - t > worstSetup)
        worstSetup = ready - t;
    if (end - ready > worstRender)
        worstRender = end - ready;
    if (end - t > worstBoth)
        worstBoth = end - t;
    for (auto &m : marks)
        if (m.tick == tick) {
            m.setup = ready - t;
            m.render = end - ready;
        }
    misses += end - ready > 1000;
    due += 1000;
    late += int32_t(end - due) > 0;
    if (rc)
        printf("retained current, request error=%u\n", rc);
    if (++tick == Blocks)
        report();
}
void command(const char *line) {
    if (!strcmp(line, "panic")) {
        stop();
        puts("muted");
        return;
    }
    if (!strcmp(line, "bootsel")) {
        stop();
        reset_usb_boot(0, 0);
    }
    if (!strcmp(line, "id")) {
        char id[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
        pico_get_unique_board_id_string(id, sizeof id);
        printf("Atlas R132 Alpha %s silent CDC %s\n", id, running ? "running" : "idle");
        return;
    }
    if (running || (strcmp(line, "run") && strcmp(line, "scan")))
        return;
    auto t = time_us_32();
    auto rc = atlas_open();
    printf("open_us=%lu status=%u\n", static_cast<unsigned long>(time_us_32() - t), rc);
    if (rc) {
        // Exercise the playable resident voice even when no volume is present.
        c.player.note(62, 96);
        int32_t sum[Frames]{};
        c.player.render(sum, Frames);
        printf("resident=%d\n", int(sum[47]));
        stop();
        return;
    }
    if (!strcmp(line, "scan")) {
        uint32_t hash = 2166136261;
        for (unsigned id = 0; id < Programs; id++)
            for (unsigned j = 0; j < 8; j++) {
                auto ptr = atlas_scan(id, j);
                if (!ptr) {
                    stop();
                    puts("scan failed");
                    return;
                }
                for (unsigned i = 0; i < Frames; i++)
                    hash = (hash ^ uint16_t(ptr[i])) * 16777619u;
            }
        printf("scan=%08lx\n", static_cast<unsigned long>(hash));
        stop();
        return;
    }
    tick = worstSetup = worstRender = worstBoth = late = misses = 0;
    running = true;
    due = time_us_32() + 1000;
}
} // namespace
int main() {
    if (watchdog_caused_reboot())
        reset_usb_boot(0, 0);
    watchdog_enable(4000, false);
    stdio_init_all();
    char line[24]{};
    unsigned n = 0;
    while (true) {
        watchdog_update();
        int ch = getchar_timeout_us(0);
        if (ch == '\r' || ch == '\n') {
            if (n && n < sizeof line) {
                line[n] = 0;
                command(line);
            }
            n = 0;
        } else if (ch >= 0 && n < sizeof line)
            line[n++] = char(ch);
        if (running)
            step();
        tight_loop_contents();
    }
}
