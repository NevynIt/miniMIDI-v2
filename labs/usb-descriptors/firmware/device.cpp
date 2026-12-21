#define MM_INCLUDE_DESCRIPTORS
#include "profile.h"
#ifdef MM_R88
#include "../r88/hooks.hpp"
#endif
#ifdef MM_R80
#include "../r80/device.hpp"
#endif
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/unique_id.h"
#include "hardware/clocks.h"
#include "hardware/structs/usb.h"
#include "hardware/structs/usb_dpram.h"
#include "hardware/structs/systick.h"
#include "tusb.h"
#include "audio.hpp"
#include "command.hpp"
#include "engine.hpp"
#ifdef MM_ENSEMBLE
#include "band.hpp"
#include "transfer.hpp"
#include "held.hpp"
#ifdef MM_STUDIO
#include "status.hpp"
#endif
#endif
#ifdef MM_DUET
#include "duet.hpp"
#include <unistd.h>
extern "C" char __StackLimit;
#endif
#ifndef MM_EXTERNAL_ENGINE
#include "studio.hpp"
#endif
#include <cstdlib>
#include <cmath>
#include <span>

extern void pico_drive_mount();
extern unsigned disk_reads;
namespace {
constexpr int N = engine::channels, block = engine::frames;
using engine::Frame;
using Queue = mm::Ring<Frame>;
Queue play, record;
#ifdef MM_EXTERNAL_ENGINE
uint32_t engineReady;
#ifdef MM_R80
uint32_t audioPulse;
#endif
#ifdef MM_ENSEMBLE
uint32_t park, parked, booted;
band::Transfer staging;
volatile bool lostMount, lostSerial;
#endif
#else
mm::Keys keysEngine;
mm::Effects effects;
#endif
struct Note {
    uint32_t generation;
    engine::Midi event;
};
mm::Ring<Note, 128> notes;
struct Shared {
    uint32_t streaming = 0, tones = 0, loop = 0, depth = 3, reset = 0, work = 0, expire = 0;
    uint32_t patch = 0;
    uint32_t frequency[N];
} control;
uint32_t get(const uint32_t& v) {
    return Queue::read(v);
}
void put(uint32_t& v, uint32_t n) {
    Queue::publish(v, n);
}
enum { Recording = 1, Playing = 2 };
uint32_t ticks_per_us;
uint32_t now() {
    return timer_hw->timerawl;
}
bool due(uint32_t t, uint32_t deadline) {
    return int32_t(t - deadline) >= 0;
}
void wake0() {
    timer_hw->intr = 1;
}
void wake1() {
    timer_hw->intr = 2;
}
void setup_alarm(int id) {
    hardware_alarm_claim(id);
    irq_set_exclusive_handler(TIMER_ALARM_IRQ_NUM(timer_hw, id), id ? wake1 : wake0);
    hw_set_bits(&timer_hw->inte, 1u << id);
    irq_set_enabled(TIMER_ALARM_IRQ_NUM(timer_hw, id), true);
    systick_hw->rvr = 0xffffff;
    systick_hw->cvr = 0;
    systick_hw->csr = 5;
}
uint32_t cycles() {
    return systick_hw->cvr;
}
uint32_t elapsed(uint32_t from, uint32_t to) {
    return (from - to) & 0xffffff;
}
// Idle is only the masked WFI interval. IRQ entry, handlers and all service
// work count as busy. WFI wakes on pending IRQ even with PRIMASK set.
struct Meter {
    uint32_t stamp, idle = 0, total = 0, busy = 0, peak = 0, windows = 0;
    void start() { stamp = cycles(); }
    void sleep(unsigned id, uint32_t deadline) {
        auto mask = save_and_disable_interrupts();
        timer_hw->alarm[id] = deadline;
        if (!due(now() + 1, deadline) && (id || !tud_task_event_ready())) {
            uint32_t s = cycles();
            __wfi();
            idle += elapsed(s, cycles());
        }
        restore_interrupts(mask);
    }
    void sample() {
        auto t = cycles(), all = elapsed(stamp, t), used = all - std::min(all, idle);
        stamp = t;
        idle = 0;
        // Keep cumulative busy/total in microseconds, well beyond a 30 minute run.
        total += (all + ticks_per_us / 2) / ticks_per_us;
        busy += (used + ticks_per_us / 2) / ticks_per_us;
        if (all)
            peak = std::max(peak, used * 1000u / all);
        ++windows;
    }
    void clear() { busy = total = peak = windows = 0; }
};
struct AudioStats {
    uint32_t under = 0, over = 0, miss = 0, worst = 0, blocks = 0, rx_depth = 0, tx_depth = 0;
    uint32_t voices = 0, polyphony = 0, events = 0, faults = 0, longestProcess = 0;
};
struct UsbStats {
    uint32_t under = 0, over = 0, rx = 0, tx = 0, midi[MM_MIDI_PORTS] = {}, drops = 0, bad = 0,
             feedback = 48 << 16, late = 0, longestRx = 0, longestTx = 0, rxPackets = 0, txPackets = 0;
};
Meter usb;
AudioStats audio_stats;
Meter audio_meter;
UsbStats stats;
critical_section_t snapshot;
uint32_t load0;
bool slices;
int16_t sine[256];
mm::Clock rx_clock, tx_clock;
bool echo = false, primed = false, capture_armed = false;
uint32_t load_value(uint32_t v) {
    return v && !due(now(), get(control.expire)) ? v : 0;
}
// Repeat ALU work on the selected core. Wall-clock bursts include preemption.
void burn(uint32_t us) {
    if (!us)
        return;
    const auto start = cycles(), ticks = us * ticks_per_us;
    do {
        __asm volatile("nop\nnop\nnop\nnop" ::: "memory");
    } while (elapsed(start, cycles()) < ticks);
}
// Bits 0..2 enable Keys, Robot voice and reverb. Bits 3..5 choose the cable.
// Tag events so a quick stop/re-arm can never play a stale note.
constexpr unsigned generationMask = 0xffff0000u, effectsMask = 0x0000ffc0u;
void patch(unsigned mask, unsigned cable, bool panic = false) {
    auto old = get(control.patch);
    auto next = mask | ((cable - 1) << 3);
    auto generation = old & generationMask;
    if (panic || ((old ^ next) & 57u))
        generation += 1u << 16;
    unsigned fx = old + (((old ^ next) & 6) ? 64u : 0u);
    put(control.patch, next | generation | (fx & effectsMask));
}
void render(Frame* data, bool valid, bool loop, AudioStats& a) {
    static uint32_t last;
    uint32_t mode = get(control.patch);
#ifdef MM_EXTERNAL_ENGINE
    static bool failed;
    engine::Midi events[engine::maxEvents];
    unsigned count = 0;
    if (((last ^ mode) & generationMask) && get(engineReady)) {
        engine::reset();
        failed = false;
    }
#else
    if ((last ^ mode) & generationMask)
        keysEngine.reset();
    if ((last ^ mode) & effectsMask)
        effects.reset();
#endif
    last = mode;
#ifdef MM_ENSEMBLE
    // Starting many FM voices at once can consume a whole 1.33 ms block.
    // Spread bursts across adjacent blocks in FIFO order. Kit hits are cheap.
    unsigned attacks = 0;
#endif
    // Bound a MIDI flood independently of the USB service loop.
    for (unsigned i = 0; i < engine::maxEvents; ++i) {
        Note n;
        if (!notes.pop(&n, 1))
            break;
        if ((mode & 1) && n.generation == (mode & generationMask)) {
#ifdef MM_EXTERNAL_ENGINE
            events[count++] = n.event;
#else
            keysEngine.midi(n.event.status, n.event.data1, n.event.data2);
#endif
            ++a.events;
#ifdef MM_ENSEMBLE
            const auto& m = n.event;
#ifdef MM_STUDIO
            if (studio::fullBatch(m, count, attacks))
#else
            if (m.port <= 2 && ((m.cin == 9 && m.data2) || m.cin == 12))
                ++attacks;
            if (attacks == 2 || count == 8)
#endif
                break;
#endif
        }
    }
#ifdef MM_EXTERNAL_ENGINE
    if (!valid)
        memset(data, 0, sizeof(Frame) * block);
    if (mode & 1) {
        static Frame out[block];
        memset(out, 0, sizeof out);
        auto start = now();
        if (!failed && !engine::process(engine::Input(data, block), out, {events, count})) {
            failed = true;
            ++a.faults;
            memset(out, 0, sizeof out);
        }
        a.longestProcess = std::max(a.longestProcess, now() - start);
        memcpy(data, out, sizeof out);
    } else if (!loop) {
        memset(data, 0, sizeof(Frame) * block);
    }
#else
    int16_t synth[block];
    if (mode & 1)
        keysEngine.render(synth);
    a.voices = keysEngine.active();
    a.polyphony = std::max(a.polyphony, a.voices);
    if constexpr (N == 4) {
        if (!(mode & 7)) {
            if (!valid || !loop)
                memset(data, 0, sizeof(Frame) * block);
            return;
        }
        for (int j = 0; j < block; j++) {
            auto& lane = data[j].sample;
            int16_t dry = valid ? lane[2] : 0;
            if (!valid || !loop)
                memset(lane, 0, sizeof lane);
            if (mode & 1)
                lane[0] = lane[1] = synth[j];
            if (mode & 6) {
                lane[2] = effects.process(dry, mode & 2, mode & 4);
                lane[3] = dry;
            }
        }
    } else if (!valid || !loop) {
        memset(data, 0, sizeof(Frame) * block);
    }
#endif
}
#ifdef MM_ENSEMBLE
__attribute__((section(".time_critical.ensemble_clock")))
#endif
void audio_core() {
#ifdef MM_STUDIO
    multicore_lockout_victim_init();
#endif
#ifdef MM_EXTERNAL_ENGINE
    put(engineReady, engine::init());
#ifdef MM_ENSEMBLE
    put(booted, 1);
#endif
#endif
    setup_alarm(1);
    Frame data[block];
    AudioStats a;
    Meter m;
    uint32_t phase[N] = {}, freq[N] = {}, inc[N] = {}, sequence = 0, rem = 0;
    uint32_t next = now() + 1333;
    bool ready = false;
    m.start();
    while (true) {
        while (!due(now(), next))
            m.sleep(1, next);
        m.sample();
#ifdef MM_R88
        r88::alive();
#endif
#ifdef MM_R80
        put(audioPulse, now());
#endif
        uint32_t target = next;
        next += 1333;
        if (++rem == 3) {
            ++next;
            rem = 0;
        }
        if (get(control.reset) != sequence) {
            sequence = get(control.reset);
            m.clear();
            a = {};
        }
#ifdef MM_ENSEMBLE
        bool swapping = get(park);
        put(parked, swapping);
#endif
        const auto enabled = get(control.streaming);
        const auto depth = get(control.depth);
        if (!(enabled & Playing)) {
            play.discard();
            ready = false;
        }
        static uint32_t previous;
        const auto mode = get(control.patch);
        if (enabled || (mode & 7) || mode != previous || a.voices || notes.size()) {
            previous = mode;
            bool valid = false;
            if (enabled & Playing) {
                if (!ready && play.size() >= depth * 48)
                    ready = true;
                if (ready) {
                    valid = play.pop(data, block);
                    if (!valid) {
                        ++a.under;
                        ready = false;
                    }
                }
            }
#ifdef MM_ENSEMBLE
            if (swapping)
                memset(data, 0, sizeof data);
            else
#endif
                render(data, valid, get(control.loop), a);
            if (enabled & Recording) {
                unsigned mask = get(control.tones);
                for (int ch = 0; ch < N; ch++) {
                    if (!(mask & (1u << ch)))
                        continue;
                    uint32_t f = get(control.frequency[ch]);
                    if (f != freq[ch]) {
                        inc[ch] = (uint64_t(f) << 32) / 48000;
                        freq[ch] = f;
                    }
                    for (auto& frame : data) {
                        frame.sample[ch] = sine[phase[ch] >> 24];
                        phase[ch] += inc[ch];
                    }
                }
                if (!record.push(data, block))
                    ++a.over;
            }
        }
        burn(load_value(get(control.work)));
        uint32_t spent = now() - target;
        a.worst = std::max(a.worst, spent);
        if (spent >= next - target) {
            ++a.miss;
#ifdef MM_EXTERNAL_ENGINE
            // An untested engine may run slower than real time. Never spend
            // the next seconds rendering an accumulating backlog of old blocks.
            next = now();
#endif
        }
        ++a.blocks;
        a.rx_depth = play.size();
        a.tx_depth = record.size();
        critical_section_enter_blocking(&snapshot);
        audio_stats = a;
        audio_meter = m;
        critical_section_exit(&snapshot);
    }
}
#ifdef MM_STUDIO
__attribute__((noinline,optimize("Os")))
#endif
void status() {
#ifdef MM_STUDIO
    duet::UsbWindow pump;
#endif
    AudioStats a;
    Meter m;
    critical_section_enter_blocking(&snapshot);
    a = audio_stats;
    m = audio_meter;
    critical_section_exit(&snapshot);
    // Send integer fields only. Formatting a full printf response on the M0+
    // was consuming a significant part of a 1 ms service window.
#ifdef MM_STUDIO
    char line[1664];
#else
    char line[1152];
#endif
    size_t used = 0;
    auto append = [&](char c) {
        if (used < sizeof line)
            line[used++] = c;
    };
    auto fields = [&](const char* name, std::span<const uint32_t> values, bool array)
        __attribute__((noinline)) {
        append(used ? ',' : '{');
        append('"');
        while (*name)
            append(*name++);
        append('"');
        append(':');
        if (array)
            append('[');
        bool comma = false;
        for (auto v : values) {
            if (comma)
                append(',');
            char digits[10];
            unsigned n = 0;
            do {
                digits[n++] = char('0' + v % 10);
                v /= 10;
            } while (v);
            while (n)
                append(digits[--n]);
            comma = true;
        }
        if (array)
            append(']');
    };
    auto field = [&](const char* name, std::initializer_list<uint32_t> values) {
        fields(name, values, values.size() > 1);
    };
    field("us", {now()});
    field("mhz", {ticks_per_us});
    field("channels", {N});
    field("streams", {get(control.streaming)});
    field("tones", {get(control.tones)});
    const auto mode = get(control.patch);
#ifdef MM_EXTERNAL_ENGINE
#ifdef MM_DUET
#ifdef MM_ENSEMBLE
#ifdef MM_STUDIO
    studio::describe(fields, field, get(engineReady), mode & 1);
#else
    uint32_t seq[15] = {}, routes[10] = {};
    if (get(engineReady))
        band::status(seq, routes);
    fields("seq", seq, true);
    fields("routes", routes, true);
    auto lanes = band::audioMap();
    field("audio", {lanes & 3, (lanes >> 2) & 3, (lanes >> 4) & 3, (lanes >> 6) & 3, (lanes >> 8) & 3,
                    (lanes >> 10) & 3});
    field("images", {band::image(0), band::image(1), band::image(2)});
#endif
#endif
#ifdef MM_STUDIO
    studio::instruments(field, uint32_t(uintptr_t(&__StackLimit) - uintptr_t(sbrk(0))));
#else
    field("knobs", {engine::knobsFor(0), engine::knobsFor(1)});
    auto panel = duet::panel();
    auto fx = duet::fxState();
    field("fx", {fx & 255, (fx >> 8) & 127, fx >> 16});
    field("duet", {panel & 15, (panel >> 4) & 15, (panel >> 8) & 15, (panel >> 12) & 15, duet::luaBytes(),
                   uint32_t(uintptr_t(&__StackLimit) - uintptr_t(sbrk(0)))});
#endif
#endif
    field("maxProcessUs", {a.longestProcess});
    field("engine", {mode & 1, get(engineReady), a.events, a.faults});
#else
    field("studio", {mode & 7, 1 + ((mode >> 3) & 7), a.voices, a.polyphony, a.events});
#endif
    field("loop", {get(control.loop)});
    field("echo", {echo});
    field("depth", {get(control.depth)});
    field("core0", {usb.busy, usb.total, usb.peak, usb.windows});
    field("core1", {m.busy, m.total, m.peak, m.windows});
    field("load", {load_value(load0), load_value(get(control.work))});
    field("sliced", {slices});
    field("maxBlockUs", {a.worst});
    field("miss", {a.miss});
    field("blocks", {a.blocks});
    field("rx", {stats.rx});
    field("tx", {stats.tx});
    field("queues", {a.rx_depth, a.tx_depth});
    field("feedback", {stats.feedback});
    field("under", {a.under + stats.under});
    field("over", {a.over + stats.over});
    field("bad", {stats.bad});
    field("late", {stats.late});
    field("gapUs", {stats.longestRx, stats.longestTx});
    field("packets", {stats.rxPackets, stats.txPackets});
    fields("midi", stats.midi, true);
    field("drops", {stats.drops});
    field("disk", {disk_reads});
    append('}');
    append('\n');
#ifdef MM_STUDIO
    auto irq = save_and_disable_interrupts();
#endif
    if (used < sizeof line && tud_cdc_write_available() >= used)
        tud_cdc_write(line, used);
#ifdef MM_STUDIO
    restore_interrupts(irq);
#endif
}
#ifdef MM_DUET
uint16_t generated[2];
#ifdef MM_ENSEMBLE
band::Held editor;
#ifdef MM_STUDIO
band::Held midiKeys;
#endif
void sessionMessage(unsigned port, unsigned status, unsigned a, unsigned b) {
    editor.input({uint8_t(port),uint8_t(status>>4),uint8_t(status),uint8_t(a),uint8_t(b)});
}
#endif
// A routing callback can run inside a UsbWindow. Do not let the
// alarm interrupt an in-flight TinyUSB write on the same core.
bool writeMidi(const uint8_t* packet) {
    auto state = save_and_disable_interrupts();
    auto ok = tud_midi_packet_write(packet);
    restore_interrupts(state);
    return ok;
}
void stopGenerated() {
#ifdef MM_ENSEMBLE
    editor = {};
#ifdef MM_STUDIO
    midiKeys = {};
#endif
#endif
    for (unsigned port = 0; port < 2; ++port) {
        for (unsigned ch = 0; ch < 16; ++ch)
            if ((generated[port] & (1u << ch)) && tud_mounted()) {
                uint8_t packet[] = {uint8_t(port * 16 + 11), uint8_t(176 + ch), 120, 0};
                if (!writeMidi(packet))
                    ++stats.drops;
            }
        generated[port] = 0;
    }
}
#endif
bool pagePlaying;
void quiet() {
#ifdef MM_ENSEMBLE
    if (get(engineReady))
        band::stop();
#endif
    pagePlaying = false;
    echo = false;
#ifdef MM_DUET
    stopGenerated();
#ifndef MM_STUDIO
    duet::fx(0, 0);
#endif
    if (get(control.patch) & 1)
        patch(0, 1, true);
#else
    patch(0, 1, true);
#endif
    put(control.tones, 0);
    put(control.loop, 0);
    load0 = 0;
    put(control.work, 0);
}
void route_packet(unsigned index, const uint8_t* packet) {
    auto mode = get(control.patch);
    bool route = mode & 1;
#ifndef MM_EXTERNAL_ENGINE
    unsigned command = packet[1] >> 4;
    route = route && index == ((mode >> 3) & 7) && command == (packet[0] & 15) &&
            (command == 8 || command == 9 || command == 11);
#endif
    if (route) {
        Note n{mode & generationMask,
               {uint8_t(index + 1), uint8_t(packet[0] & 15), packet[1], packet[2], packet[3]}};
        if (!notes.push(&n, 1)) {
            ++stats.drops;
            patch(mode & 7, 1 + ((mode >> 3) & 7), true);
        }
    }
}
// The offline page needs only Web Serial. Keep USB packet counters separate.

#ifdef MM_STUDIO
__attribute__((noinline,optimize("Os"),section(".flashdata.studio_commands")))
#endif
void command(const char* s) {
    unsigned args[3] = {};
    auto& x = args[0];
    auto& y = args[1];
    auto& z = args[2];
#ifdef MM_DUET
#ifdef MM_ENSEMBLE
    // Frame hardware replies separately from asynchronous Lua terminal text.
    const bool tagged = s[0] == '@';
    if (tagged) {
        ++s;
        tud_cdc_write_str("\n\x1e");
    }
#ifdef MM_STUDIO
    {
#ifdef MM_R88
        if (tagged && r88::command(s))
            return;
#endif
        char reply[1024] = "ERR";
        if (get(engineReady) && studio::manage(s, reply, sizeof reply, staging, get(control.streaming))) {
            tud_cdc_write_str(reply);
            tud_cdc_write_str("\n");
            return;
        }
    }
#endif
    if (!strncmp(s, "score ", 6)) {
        char reply[1024];
        if (get(engineReady) && band::scoreEdit(s, reply, sizeof reply))
            tud_cdc_write_str(reply);
        else
            tud_cdc_write_str("ERR");
        tud_cdc_write_str("\n");
        return;
    }
#ifndef MM_STUDIO
    unsigned request[2];
    if (mm::match(s, "upload", request, 2) || !strncmp(s, "chunk ", 6) || !strcmp(s, "install")) {
        bool ok = false;
        if (!strncmp(s, "upload ", 7))
            ok = staging.begin(request[0], request[1]);
        else if (!strncmp(s, "chunk ", 6))
            ok = staging.append(s + 6);
        else if (staging.slot && staging.size == staging.expected && get(engineReady)) {
            // Keep streaming silence while the USB core validates the new image.
            // Neither the old nor the replacement rack is accessed concurrently.
            band::stop();
            put(park, 1);
            auto until = now() + 12000;
            while (!get(parked) && !due(now(), until))
                if (tud_task_event_ready())
                    tud_task_ext(0, false);
            if (get(parked))
                ok = duet::upload(staging.slot, staging.bytes, staging.size);
            patch(1, 1, true);
            put(park, 0);
            until = now() + 12000;
            while (get(parked) && !due(now(), until))
                if (tud_task_event_ready())
                    tud_task_ext(0, false);
            staging.slot = 0;
        }
        tud_cdc_write_str(ok ? "OK\n" : "ERR\n");
        return;
    }
#endif
#ifdef MM_STUDIO
    if (get(engineReady) && mm::match(s, "encoder", args, 2) && x >= 48 && x <= 55 && y <= 127) {
        duet::send(1, 190, x, y);
        tud_cdc_write_str("OK\n");
        return;
    }
#endif
    bool accepted = false;
    if (get(engineReady) && band::command(s, accepted)) {
        if (!accepted) {
            tud_cdc_write_str("ERR\n");
            return;
        }
        if (!(get(control.patch) & 1))
            patch(1, 1);
        pagePlaying = true;
    } else
#endif
        if ((mm::match(s, "fx", args, 2) || mm::match(s, "fx", args, 3)) && x <= 3 && y <= 127 && z <= 1) {
        duet::fx(x, y | (z << 8));
        if (!(get(control.patch) & 1))
            patch(1, 1);
    } else if (mm::match(s, "program", args, 2) && x >= 1 && x <= 2 && y < 4) {
        duet::send(x, 192, y, 0);
    } else if (mm::match(s, "cc", args, 3) && x >= 1 && x <= 2 && y < 128 && z < 128) {
        duet::send(x, 176, y, z);
    } else
#endif
#ifdef MM_DUET
        if (mm::match(s, "key", args, 3) && x >= 1 && x <= 2 && y < 128 && z < 128) {
#ifdef MM_ENSEMBLE
        if (!get(engineReady)) {
            tud_cdc_write_str("ERR\n");
            return;
        }
        if (!(get(control.patch) & 1))
            patch(1, 1);
        sessionMessage(x, z ? 0x9f : 0x8f, y, z);
#else
        duet::send(x, z ? 0x9f : 0x8f, y, z);
#endif
#else
    if (mm::match(s, "key", args, 3) && x >= 1 && x <= MM_MIDI_PORTS && y < 128 && z < 128 &&
        (get(control.patch) & 1)) {
        uint8_t packet[] = {uint8_t(z ? 9 : 8), uint8_t(z ? 0x9f : 0x8f), uint8_t(y), uint8_t(z)};
        route_packet(x - 1, packet);
#endif
        pagePlaying = true;
    } else if (!strcmp(s, "status"))
        status();
    else if (!strcmp(s, "clear")) {
        usb.clear();
        stats = {};
        put(control.reset, get(control.reset) + 1);
    }
#ifdef MM_EXTERNAL_ENGINE
    else if (mm::match(s, "engine", args, 1) && x < 2 && (!x || get(engineReady))) {
#ifdef MM_ENSEMBLE
        if (!x && get(engineReady))
            band::stop();
#endif
        patch(x, 1, true);
    }
#else
    else if (N == 4 && mm::match(s, "patch", args, 2) && x < 8 && y >= 1 && y <= MM_MIDI_PORTS)
        patch(x, y);
#endif
    else if (mm::match(s, "loop", args, 1) && x < 2)
        put(control.loop, x);
    else if (mm::match(s, "tones", args, 1) && x < (1u << N))
        put(control.tones, x);
    else if (mm::match(s, "tone", args, 2) && x >= 1 && x <= N && y >= 20 && y <= 20000)
        put(control.frequency[x - 1], y);
    else if (mm::match(s, "echo", args, 1) && x < 2)
        echo = x;
    else if (mm::match(s, "depth", args, 1) && x >= 2 && x <= 12 && !get(control.streaming))
        put(control.depth, x);
    else if (mm::match(s, "load", args, 3) && x <= 980 && y <= 1500 && z <= 1) {
        put(control.expire, now() + 15000000);
        load0 = x;
        put(control.work, y);
        slices = z;
    }
#ifdef MM_DUET
    else if (!strcmp(s, "quiet")) {
        duet::close();
        quiet();
#ifdef MM_ENSEMBLE
    } else if (tagged) {
        tud_cdc_write_str("ERR\n");
        return;
#endif
    } else if (*s) {
        duet::line(s);
        return;
    }
#else
    else if (!strcmp(s, "quiet"))
        quiet();
#endif
    else {
        tud_cdc_write_str("ERR\n");
        return;
    }
    if (strcmp(s, "status"))
        tud_cdc_write_str("OK\n");
}
void service() {
    uint8_t packet[4];
    for (int i = 0; i < 64 && tud_midi_packet_read(packet); ++i) {
#ifdef MM_R80
        if (r80::busy())
            continue;
#endif
        unsigned index = packet[0] >> 4;
        if (index >= MM_MIDI_PORTS) {
            ++stats.bad;
            continue;
        }
        stats.midi[index]++;
#ifdef MM_DUET
        if (!echo && !(get(control.patch) & 1) && get(engineReady) && (packet[0] & 15) >= 8 &&
            (packet[0] & 15) <= 14)
            patch(1, 1);
#endif
#ifdef MM_ENSEMBLE
        if (!echo && (get(control.patch) & 1) && get(engineReady))
#ifdef MM_STUDIO
            midiKeys.input({uint8_t(index + 1), uint8_t(packet[0] & 15), packet[1], packet[2], packet[3]});
#else
            band::input({uint8_t(index + 1), uint8_t(packet[0] & 15), packet[1], packet[2], packet[3]});
#endif
#else
        route_packet(index, packet);
#endif
        if (echo && !tud_midi_packet_write(packet))
            ++stats.drops;
    }
#ifdef MM_R80
    while (tud_cdc_available())
        r80::incoming(tud_cdc_read_char(), command, quiet);
#elif defined(MM_R88)
    while (tud_cdc_available())
        r88::receive(tud_cdc_read_char(), command);
#else
#ifdef MM_DUET
    static char buffer[768];
#else
    static char buffer[96];
#endif
    static unsigned used;
    static bool invalid;
    while (tud_cdc_available()) {
        int c = tud_cdc_read_char();
        if (c == '\n' || c == '\r') {
            if (used || invalid) {
                buffer[used] = 0;
                command(invalid ? "" : buffer);
                invalid = false;
                used = 0;
                tud_cdc_write_flush();
            }
        } else if (c >= 32 && c <= 126 && used < sizeof(buffer) - 1)
            buffer[used++] = c;
        else
            invalid = true;
    }
#endif
}
} // namespace
#ifdef MM_DUET
#ifdef MM_ENSEMBLE
#ifdef MM_STUDIO
void studio::arm() {
    if (!(get(::control.patch) & 1))
        patch(1, 1);
}
bool studio::pauseEngine(bool paused) {
    if (!paused)
        patch(1, 1, true);
    put(park, paused);
    auto until = now() + 16000;
    while (bool(get(parked)) != paused && !due(now(), until))
        if (tud_task_event_ready())
            tud_task_ext(0, false);
    if (bool(get(parked)) == paused)
        return true;
    put(park, 0);
    return false;
}
#endif
void band::release() {
    stopGenerated();
    uint8_t panic[4] = {};
    route_packet(3, panic);
}
void band::output(unsigned dest, engine::Midi m) {
    uint8_t packet[] = {m.cin, m.status, m.data1, m.data2};
    if (dest < 3) {
        route_packet(dest, packet);
        return;
    }
    unsigned port = dest - 3;
    packet[0] |= port << 4;
    if (m.cin == 9 && m.data2)
        generated[port] |= 1u << (m.status & 15);
    if (!writeMidi(packet))
        ++stats.drops;
}
#endif
void duet::send(int port, int status, int a, int b) {
    if (port == 0 && status == 176) {
        stopGenerated();
        patch(0, 1, true);
        return;
    }
    if (!port)
        port = 1;
    if (port < 1 || port > 2 || status < 128 || status >= 240 || unsigned(a) > 127 || unsigned(b) > 127 ||
        !get(engineReady))
        return;
    if (!(get(control.patch) & 1))
        patch(1, 1);
#ifdef MM_ENSEMBLE
    // All generated notes, including Lua, use the same Keys A/B rows as
    // incoming USB MIDI. Only an explicit USB cable should write back.
    sessionMessage(port, status, a, b);
#else
    uint8_t packet[] = {uint8_t(((port - 1) << 4) | (status >> 4)), uint8_t(status), uint8_t(a), uint8_t(b)};
    if ((status >> 4) == 9 && b)
        generated[port - 1] |= 1u << (status & 15);
    route_packet(port - 1, packet);
    if (!tud_midi_packet_write(packet))
        ++stats.drops;
#endif
    pagePlaying = true;
}
#endif
extern "C" {
uint8_t const* tud_descriptor_device_cb() {
#ifdef R88_BOTH
    if (r88::solo()) return r88::device();
#endif
    return device_bytes;
}
uint8_t const* tud_descriptor_configuration_cb(uint8_t) {
#ifdef R88_BOTH
    if (r88::solo()) return r88::config();
#endif
    return desc_fs_configuration;
}
uint16_t const* tud_descriptor_string_cb(uint8_t id, uint16_t) {
#ifdef R88_BOTH
    if (r88::solo()) return r88::string(id);
#endif
    static uint16_t chars[32];
    if (id >= sizeof(string_desc_arr) / sizeof(*string_desc_arr))
        return nullptr;
    char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
    size_t n = 1;
    if (!id)
        chars[1] = 0x409;
    else {
        const char* s = string_desc_arr[id];
        if (id == 3) {
            pico_get_unique_board_id_string(serial, sizeof serial);
            s = serial;
        }
        n = strlen(s);
        for (size_t i = 0; i < n; ++i)
            chars[i + 1] = s[i];
    }
    chars[0] = (3 << 8) | (n * 2 + 2);
    return chars;
}
bool tud_audio_get_req_entity_cb(uint8_t port, tusb_control_request_t const* req) {
    if ((req->wIndex >> 8) != MM_CLOCK)
        return false;
    uint32_t rate = 48000;
    uint8_t range[] = {1, 0, 128, 187, 0, 0, 128, 187, 0, 0, 0, 0, 0, 0}, valid = 1;
    if (req->wValue == 0x100 && req->bRequest == 1)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, &rate, 4);
    if (req->wValue == 0x100 && req->bRequest == 2)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, range, 14);
    if (req->wValue == 0x200 && req->bRequest == 1)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, &valid, 1);
    return false;
}
void tud_audio_feedback_params_cb(uint8_t, uint8_t, audio_feedback_params_t* params) {
    params->sample_freq = 48000;
    params->method = AUDIO_FEEDBACK_METHOD_DISABLED;
}
bool tud_audio_set_itf_close_EP_cb(uint8_t, tusb_control_request_t const* req) {
    unsigned bit = req->wIndex == MM_CAPTURE ? Recording : Playing;
    // TinyUSB 86ad6e56 allocates RP2040 ISO endpoints once. Alternate 0
    // skips dcd_edpt_close, leaving AVAIL set on the last queued packet.
    // The host has stopped polling. Disarm the matching direction(s) only.
    uint32_t mask = save_and_disable_interrupts();
    if (bit == Recording) {
        capture_armed = false;
#ifdef R88_BOTH
        if (r88::solo()) r88::closeStream();
#endif
        usb_dpram->ep_ctrl[0].in = 0;
        usb_dpram->ep_buf_ctrl[1].in = 0;
    } else {
        usb_dpram->ep_ctrl[1].out = 0;
        usb_dpram->ep_ctrl[1].in = 0;
        usb_dpram->ep_buf_ctrl[2].out = 0;
        usb_dpram->ep_buf_ctrl[2].in = 0;
    }
    restore_interrupts(mask);
    put(control.streaming, get(control.streaming) & ~bit);
    return true;
}
bool tud_audio_set_itf_cb(uint8_t, tusb_control_request_t const* req) {
    if (!req->wValue)
        return true;
    if (req->wIndex == MM_CAPTURE) {
        tx_clock = {};
        primed = false;
        capture_armed = true;
    } else if (req->wIndex == MM_PLAYBACK) {
        rx_clock = {};
        put(control.streaming, get(control.streaming) | Playing);
        tud_audio_fb_set(48 << 16);
    }
    return true;
}
bool tud_audio_rx_done_post_read_cb(uint8_t, uint16_t n, uint8_t, uint8_t, uint8_t) {
    Frame packet[49];
    uint32_t t = now();
    unsigned bytes = tud_audio_read(packet, std::min<unsigned>(sizeof packet, n));
    if (n != bytes || n % sizeof(Frame))
        ++stats.bad;
    if (!n)
        return true;
    unsigned count = bytes / sizeof(Frame);
    if (!play.push(packet, count))
        ++stats.over;
    stats.rx += count;
    ++stats.rxPackets;
    if (rx_clock.started) {
        stats.longestRx = std::max(stats.longestRx, t - rx_clock.last);
        if (t - rx_clock.last > 1800)
            ++stats.late;
    }
    stats.feedback = rx_clock.feedback(t, count);
    tud_audio_fb_set(stats.feedback);
    return true;
}
bool tud_audio_tx_done_pre_load_cb(uint8_t, uint8_t, uint8_t, uint8_t) {
#ifdef R88_BOTH
    if (r88::solo()) return r88::transmit();
#endif
    Frame packet[49] = {};
    uint32_t t = now();
    int count = 48;
    if (capture_armed) {
        // SET_INTERFACE may precede the first poll by many USB frames.
        record.discard();
        put(control.streaming, get(control.streaming) | Recording);
        capture_armed = false;
    }
    if (get(control.streaming) & Recording) {
        ++stats.txPackets;
        if (tx_clock.started) {
            stats.longestTx = std::max(stats.longestTx, t - tx_clock.last);
            if (t - tx_clock.last > 1800)
                ++stats.late;
        }
        count = tx_clock.capture_count(t);
        if (!primed && record.size() >= get(control.depth) * 48)
            primed = true;
        if (primed && !record.pop(packet, count)) {
            primed = false;
            ++stats.under;
        }
    }
    stats.tx += count;
    if (tud_audio_write(reinterpret_cast<uint8_t*>(packet), count * sizeof(Frame)) != count * sizeof(Frame))
        ++stats.bad;
    return true;
}
void tud_cdc_line_state_cb(uint8_t, bool dtr, bool) {
#ifdef MM_R88
    if (!dtr) r88::detached(false);
    if (r88::solo()) return;
#endif
#ifdef MM_R80
    if (!dtr)
        r80::disconnect();
#endif
#ifdef MM_DUET
    if (!dtr)
        duet::disconnect();
#endif
#ifdef MM_ENSEMBLE
    if (!dtr)
        lostSerial = true;
#else
    if (!dtr && pagePlaying)
        quiet();
#endif
}
void tud_mount_cb() {
    pico_drive_mount();
}
void tud_umount_cb() {
#ifdef MM_R88
    r88::detached(true);
    if (r88::solo()) return;
#endif
#ifdef MM_R80
    r80::disconnect();
#endif
#ifdef MM_DUET
    duet::disconnect();
#endif
    put(control.streaming, 0);
    capture_armed = false;
#ifdef MM_ENSEMBLE
    lostMount = true;
    lostSerial = true;
#else
    quiet();
#endif
}
}
int main() {
#ifdef MM_R88
    r88::boot();
#endif
    critical_section_init(&snapshot);
    ticks_per_us = clock_get_hz(clk_sys) / 1000000;
    for (int i = 0; i < 256; i++)
        sine[i] = int16_t(4096 * sin(6.28318530718 * i / 256));
    for (unsigned ch = 0; ch < N; ch++)
        put(control.frequency[ch], 220 + 110 * ch);
#ifdef MM_EXTERNAL_ENGINE
#ifdef MM_ENSEMBLE
    // The package loader peaks above 22 KiB at startup. After publication
    // only the top 12 KiB belong to audio. The lower 24 KiB become the
    // existing leased Lua PSP, including offline patch validation.
    alignas(8) static uint32_t engineStack[9216];
#ifdef R88_BOTH
    if (r88::solo())
        r88::startSolo(engineStack, sizeof engineStack);
#endif
#else
    alignas(8) static uint32_t engineStack[8192];
#endif
    multicore_launch_core1_with_stack(audio_core, engineStack, sizeof engineStack);
#else
    multicore_launch_core1(audio_core);
#endif
#ifdef MM_DUET
#ifdef MM_ENSEMBLE
    while (!get(booted))
        tight_loop_contents();
    duet::workspace(engineStack);
#ifdef MM_STUDIO
    studio::workspace(engineStack);
#endif
#endif
    duet::init();
#endif
    setup_alarm(0);
    tusb_init();
#ifdef MM_STUDIO
    if (get(engineReady))
        studio::boot();
#endif
#ifdef MM_R80
    r80::init();
#endif
    usb.start();
    uint32_t next = now() + 1000, part = 0;
    while (true) {
#ifdef MM_R88
        r88::poll();
#endif
        if (tud_task_event_ready()) {
            tud_task_ext(0, false);
            if (tud_mounted())
                service();
        }
#ifdef MM_STUDIO
        // The alarm can move packets into the class FIFOs during a long
        // command, leaving no TinyUSB event to wake the foreground. Drain
        // that input too, even when both audio streams are idle.
        else if (tud_mounted() && (tud_cdc_available() || tud_midi_available()))
            service();
#endif
#ifdef MM_DUET
#ifdef MM_ENSEMBLE
        if (lostSerial) {
            lostSerial = false;
            staging.slot = 0;
#ifdef MM_STUDIO
            studio::cancel();
#endif
            editor.release(get(control.patch) & 1);
        }
        if (lostMount) {
            lostMount = false;
#ifdef MM_STUDIO
            midiKeys.release(get(control.patch) & 1);
            // A powered board keeps the score running after USB unmount.
            if (!studio::read("seq", 1))
#endif
                quiet();
        }
#endif
#ifdef MM_STUDIO
#ifdef MM_R80
        if (!r80::busy() && !studio::locked())
#else
        if (!studio::locked())
#endif
#else
        if (tud_mounted())
#endif
            duet::poll();
#endif
#ifdef MM_R80
        r80::poll(get(engineReady), get(audioPulse), quiet);
#endif
        auto t = now();
        if (due(t, next)) {
            usb.sample();
#ifdef MM_ENSEMBLE
            if ((get(control.patch) & 1) && get(engineReady))
                // Keep musical time through a slow serial command. Bound the
                // burst after a debugger halt or extended suspension.
                band::advance(1 + std::min<uint32_t>(19, (t - next) / 1000));
#endif
            if ((load0 || get(control.work)) && due(t, get(control.expire))) {
                load0 = 0;
                put(control.work, 0);
            }
#ifdef MM_ENSEMBLE
            next += (1 + (t - next) / 1000) * 1000;
#else
            next += 1000;
            if (due(t, next))
                next = t + 1000;
#endif
            part = 0;
            if (!slices)
                burn(load_value(load0));
        }
        if (slices && load_value(load0) && part < 10) {
            auto slot = next - 1000 + 100 * part;
            if (due(now(), slot)) {
                ++part;
                burn(load0 / 10);
                continue;
            }
            if (!tud_task_event_ready())
                usb.sleep(0, slot);
        } else if (!tud_task_event_ready())
            usb.sleep(0, next);
    }
}
