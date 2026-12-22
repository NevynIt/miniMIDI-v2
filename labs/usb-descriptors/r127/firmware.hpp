#pragma once
// The USB foreground loop runs on both targets and the memory DCD test.
#include "device.hpp"
#include <cstdio>
#include <cstdlib>
#include <cinttypes>

namespace {
using namespace usb127;
constexpr Role here = Role(R127_ROLE);
constexpr char letter = "ABC"[R127_ROLE];
static Bus<here> bus;
static bool ready = false;
static bool announced = false;
static uint32_t boundary, worstFifo, worstUsb;
static uint32_t limit;
static bool failed;

static void stop() {
    const auto irq = save_and_disable_interrupts();
    streaming = announced = false;
    port.stop();
    restore_interrupts(irq);
    bus.stop();
    if (tud_mounted())
        tud_audio_n_fb_set(0, nominal);
}
static void step(uint32_t k, const Wire* a, const Wire*, const Wire* c, Wire* tx) {
    boundary = time_us_32();
    Stereo from{}, to{};
    if (!port.decode(k, here == Role::A ? c : a, from, port.source.joined))
        failed = true;
    const auto irq = save_and_disable_interrupts();
    const auto before = time_us_32();
    streaming = !failed;
    if (!failed && port.source.joined) {
        port.in.record(from);
        port.out.playback(to);
    }
    const auto cost = time_us_32() - before;
    restore_interrupts(irq);
    if (cost > worstFifo)
        worstFifo = cost;
    if (failed)
        port.gate.panic();
    port.encode(k + Hop, *tx, to);
}
static void reply(const char* s) {
    if (tud_cdc_write_available() >= strlen(s)) {
        tud_cdc_write_str(s);
        tud_cdc_write_flush();
    }
}
static void stats() {
    const auto& t = bus.timing;
    const auto& s = port.source;
    const auto& d = port.dest;
    static char line[480];
    snprintf(line, sizeof line,
             "R127 %c run=%" PRIu32 " state=%u blocks=%" PRIu32 " total=%" PRIu32
             " good=%u bad=%u late=%" PRIu32 " flags=%" PRIu32 " missed=%" PRIu32 " "
             "over750=%" PRIu32 " service=%" PRIu32 " age=%" PRIu32 " copy=%" PRIu32 " poll=%" PRIu32
             " skew=%" PRIu32 " backlog=%" PRIu32 " fifo=%" PRIu32 " usb=%" PRIu32 " "
             "elapsed=%" PRIu32 "\n",
             letter, port.plan.run, unsigned(bus.state), t.blocks, limit, port.good, port.bad, t.late,
             t.flags, t.misses, t.overTarget, t.maxService, t.maxAge, t.maxCopy, t.maxPoll, t.maxSkew,
             t.maxBacklog, worstFifo, worstUsb, t.lastUs - t.firstUs);
    reply(line);
    snprintf(line, sizeof line,
             "midi rx=%u tx=%u loss=%" PRIu32 " spills=%" PRIu32
             " retired=%u resets=%u malformed=%u rejected=%u stale=%u "
             "drops=%u badBatch=%u writeFault=%u\n",
             s.accepted, d.sent, s.queue.dropped, s.queue.spilled, s.retired, d.resets, malformed, s.rejected,
             d.rejects, d.drops, port.wrongMidi, writeFault);
    reply(line);
    for (auto* l : {&port.out, &port.in}) {
        snprintf(line, sizeof line,
                 "%s packets=%u frames=%u low=%u high=%u short=%u long=%u faults=%u primes=%u\n",
                 l == &port.out ? "out" : "in", l->packets, l->frames, l->low, l->high, l->shortPackets,
                 l->longPackets, l->faults, l->primings);
        reply(line);
    }
    snprintf(line, sizeof line,
             "usb outFrames=%" PRIu32 " inFrames=%" PRIu32 " outPackets=%" PRIu32 " inPackets=%" PRIu32
             " fbMin=%" PRIu32 " fbMax=%" PRIu32 "\n",
             counts.outFrames, counts.inFrames, counts.outPackets, counts.inPackets, counts.lo, counts.hi);
    reply(line);
    reply("end\n");
}

static void command(const char* s) {
    if (!strcmp(s, "panic") || !strcmp(s, "abort")) {
        stop();
        return reply("OK stopped\n");
    }
    if (!strcmp(s, "bootsel")) {
        stop();
        reset_usb_boot(0, 0);
    }
    if (!strcmp(s, "reboot")) {
        stop();
        watchdog_reboot(0, 0, 20);
        while (true)
            tight_loop_contents();
    }
    if (!strcmp(s, "id")) {
        char line[96];
#ifdef R143_PANEL
        snprintf(line, sizeof line, "R143 %c ready=%u busy=%u oe=%x run=%" PRIu32 "\n", letter, ready,
                 bus.running(), outputs(), port.plan.run);
#else
        snprintf(line, sizeof line, "R127 %c ready=%u busy=%u run=%" PRIu32 "\n", letter, ready,
                 bus.running(), port.plan.run);
#endif
        return reply(line);
    }
    if (bus.running()) {
        if (!strcmp(s, "tick") && port.source.joined) {
            uint32_t now = time_us_32();
            if (now - port.source.renewed >= LeaseUs)
                leave();
            else
                port.source.join(now);
        }
        if (!strcmp(s, "join")) {
            leave();
            port.source.join(time_us_32());
        }
        if (!strcmp(s, "leave"))
            leave();
        return;
    }
    if (!strcmp(s, "stats"))
        return stats();
    if (!strncmp(s, "arm ", 4) && ready) {
        char* end;
        const auto run = strtoul(s + 4, &end, 10);
        if (s[4] < '1' || s[4] > '9' || !run || run >= UINT32_MAX || *end != ' ')
            return reply("ERR run\n");
        const auto n = strtoul(end + 1, &end, 10);
        if (n < 16 || n > MaxBlocks || *end != ' ' || end[1] < '0' || end[1] > '5' || end[2])
            return reply("ERR arm\n");
        const auto irq = save_and_disable_interrupts();
        const bool ok = port.trial(here, run, end[1] - '0');
        restore_interrupts(irq);
        if (!ok)
            return reply("ERR stale\n");
        counts = {};
        malformed = writeFault = worstFifo = worstUsb = 0;
        failed = false;
        limit = n;
        boundary = time_us_32();
        port.source.join(boundary);
        if (!bus.arm(n, [](uint32_t k, Wire& tx) { port.encode(k, tx, {}); })) {
            stop();
            return reply("ERR bus\n");
        }
        return reply("OK arm\n");
    }
    reply("ERR idle\n");
}
static void serial() {
    static char line[64];
    static size_t length = 0;
    static bool overflow = false;
    if (!tud_cdc_connected()) {
        length = 0;
        overflow = false;
        return;
    }
    for (unsigned i = 0; i < 64 && tud_cdc_available(); ++i) {
        int ch = tud_cdc_read_char();
        if (ch == '\r')
            continue;
        if (ch == '\n') {
            line[length] = 0;
            if (!overflow && length)
                command(line);
            length = 0;
            overflow = false;
        } else if (ch < 32 || ch > 126 || length == sizeof(line) - 1)
            overflow = true;
        else
            line[length++] = char(ch >= 'A' && ch <= 'Z' ? ch + 32 : ch);
    }
}

static void service() {
    const uint32_t now = time_us_32();
    tud_task_ext(0, false);
    if (tud_mounted()) {
        serial();
        // Check before accepting a new heartbeat as well as after USB work.
        if (port.source.joined && time_us_32() - port.source.renewed >= LeaseUs)
            leave();
        const auto dt = time_us_32() - boundary;
        receiveMidi(uint8_t(dt < 1000 ? dt * 48 / 1000 : 47));
        transmitMidi();
    }
    if (!bus.running()) {
        announced = false;
        return;
    }
    auto duration = time_us_32() - now;
    if (duration > worstUsb)
        worstUsb = duration;
    bus.poll(step);
    if (!bus.running() || failed) {
        stop();
        if (tud_cdc_connected())
            reply("DONE\n");
    } else if (bus.timing.blocks && !announced) {
        announced = true;
        reply("GO\n");
    }
}
} // namespace
