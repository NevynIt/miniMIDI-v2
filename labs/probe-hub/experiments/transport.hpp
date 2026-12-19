#include "hardware/sync.h"
#include "stamps.hpp"
namespace tdm {
constexpr uint words = 8, period = 32, count = 8192, mask = count - 1;
alignas(1024) static uint32_t tx[3][period][words];
alignas(32768) static volatile uint32_t samples[2][count];
static uint rate, active, begin, last, max_pause, last_data;
static int dma[4];
static uint master, slave, rx;
struct Stream {
    uint peer, read, frames, bad, seqerr, miss, peak, first, got, want, on, off, cc, expected;
};
static Stream stream[2];
static stamps::Codec codec;
alignas(8192) static uint32_t live[stamps::depth][words];
static stamps::Returns responses[2];
static uint lead, late;

static void prepare_stamps(uint delay) {
    lead = delay;
    late = 0;
    for (auto &r : responses)
        r = {};
    if (!lead)
        return;
    codec.prepare(tx);
    for (unsigned i = 0; i < stamps::depth; i++) {
        auto frame = live[i];
        memcpy(frame, tx[board][i & 31], words * sizeof(uint32_t));
        frame[4] = board ? stamps::none : i;
        frame[5] = board ? 0 : frame[2];
        frame[7] = codec.checksum(board, i, frame[4], frame[5]);
    }
}

// A replenishes each transmitted slot for the next DMA revolution. B and C
// schedule the received timestamp and event for a particular future frame.
// Skip a slot if DMA is already reading it, even after an interrupt delay.
static void schedule(uint pos, uint stamp, uint event) {
    auto frame = live[pos & (stamps::depth - 1)];
    uint crc = codec.checksum(board, pos, stamp, event);
    auto irq = save_and_disable_interrupts();
    const uint next = (~dma_channel_hw_addr(dma[0])->transfer_count + 7u) / 8u;
    if (pos <= next)
        ++late;
    else {
        frame[4] = stamp;
        frame[5] = event;
        frame[7] = crc;
        __dmb();
    }
    restore_interrupts(irq);
}

static void timing() {
    char pair[2][155];
    for (uint i = 0; i < 2; ++i) {
        auto &r = responses[i];
        snprintf(pair[i], sizeof pair[i], "%c hits=%lu stale=%lu first=%lu max=%lu order=%lu active=%lu",
                 'A' + stream[i].peer, (unsigned long)r.good, (unsigned long)r.stale,
                 (unsigned long)r.first_stale, (unsigned long)r.max_delay, (unsigned long)r.out_of_order,
                 (unsigned long)r.playing);
    }
    reply("TIMING lead=%u tx_late=%u %s %s", lead, late, pair[0], pair[1]);
}

// Capture one small, complete phrase from C at A, starting at its note-on.
struct Event {
    uint32_t audio, midi;
};
static Event phrase[2048];
static uint length;
static bool record, beat;
static uint last_beat;
static void replay() {
    if (length != 2048)
        return reply("RAM incomplete=%u", length);
    uint errors = 0, on = 0, off = 0, cc = 0, hash = 0x811c9dc5, active_notes = 0;
    for (uint i = 0; i < length; ++i) {
        auto &v = phrase[i];
        auto ref = tx[2][i & 31];
        errors += (ref[1] != v.audio || ref[2] != v.midi);
        hash = (hash ^ v.audio) * 16777619u;
        uint cmd = v.midi >> 24;
        if (cmd == 9) {
            ++on;
            errors += active_notes != 0;
            active_notes = 1;
        }
        if (cmd == 8) {
            ++off;
            errors += active_notes != 1;
            active_notes = 0;
        }
        if (cmd == 11)
            ++cc;
    }
    reply("RAM frames=%u hash=%08x midi=%u/%u/%u active=%u bad=%u", length, hash, on, off, cc, active_notes,
          errors);
}
static void init() {
    for (int i = 0; i < 4; i++)
        dma[i] = dma_claim_unused_channel(true);
    master = pio_add_program(pio1, &leader_program);
    slave = pio_add_program(pio1, &follower_program);
    rx = pio_add_program(pio1, &listen_program);
    for (uint i = 4; i <= 9; ++i) {
        gpio_init(i);
        gpio_pull_down(i);
    }
    // One short PCM ramp and an eight-message MIDI burst per 32-frame period.
    // The full reference table is checked on reception, including filler words.
    for (uint i = 0; i < 3; i++)
        for (uint k = 0; k < period; k++) {
            auto p = tx[i][k];
            p[0] = 0xa55a0000u | (i << 8) | k;
            p[1] = ((k * 2048) << 16) | (65535 - k * 2048);
            p[2] = k == 0 ? 0x09903c50 : k == 7 ? 0x08803c00 : k < 7 ? 0x0bb00100 | k : 0;
            p[3] = 0x12340000u | (k << 8) | i;
            p[4] = 0xf0f0f0f0;
            p[5] = 0xaaaaaaaa;
            p[6] = 0x0000ffff;
            uint crc = 0xffffffff;
            for (uint n = 0; n < 7; n++) {
                crc ^= p[n];
                for (int j = 0; j < 32; j++)
                    crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
            }
            p[7] = ~crc;
        }
}
static void stop() {
    if (!rate)
        return;
    pio_set_sm_mask_enabled(pio1, 7, false);
    for (int i = 0; i < 3; i++) {
        dma_channel_abort(dma[i]);
        pio_sm_clear_fifos(pio1, i);
    }
    for (uint i = 4; i <= 9; ++i) {
        gpio_init(i);
        gpio_pull_down(i);
    }
    rate = 0;
    if (beat) {
        panel::clear();
        beat = false;
    }
    record = false;
}
static void arm(uint hz, uint lanes, uint delay = 0) {
    prepare_stamps(delay);
    rate = hz;
    active = lanes;
    for (uint i = 4; i <= 9; ++i)
        pio_gpio_init(pio1, i);
    pio_sm_set_consecutive_pindirs(pio1, 0, 4, 6, false);
    pio1->fdebug = 0xffffffff;
    for (int i = 0; i < 2; ++i) {
        uint sm = i + 1, peer = (board + sm) % 3;
        stream[i] = {peer};
        auto cfg = listen_program_get_default_config(rx);
        sm_config_set_in_pins(&cfg, 4 + peer);
        sm_config_set_in_shift(&cfg, false, true, 32);
        sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
        pio_sm_init(pio1, sm, rx, &cfg);
        auto conf = dma_channel_get_default_config(dma[sm]);
        channel_config_set_read_increment(&conf, false);
        channel_config_set_write_increment(&conf, true);
        channel_config_set_ring(&conf, true, 15);
        channel_config_set_dreq(&conf, pio_get_dreq(pio1, sm, false));
        dma_channel_configure(dma[sm], &conf, samples[i], &pio1->rxf[sm], UINT32_MAX, true);
    }
    auto cfg = board ? follower_program_get_default_config(slave) : leader_program_get_default_config(master);
    sm_config_set_out_pins(&cfg, 4 + board, 1);
    sm_config_set_set_pins(&cfg, 4 + board, 1);
    sm_config_set_out_shift(&cfg, false, true, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    if (!board) {
        sm_config_set_clkdiv(&cfg, clock_get_hz(clk_sys) / (hz * 512.f));
        sm_config_set_sideset_pins(&cfg, 8);
        pio_sm_set_pins_with_mask(pio1, 0, 0, (3u << 8) | (1u << 4));
        pio_sm_set_consecutive_pindirs(pio1, 0, 8, 2, true);
        if (lanes & 1)
            pio_sm_set_consecutive_pindirs(pio1, 0, 4, 1, true);
    }
    pio_sm_init(pio1, 0, board ? slave : master, &cfg);
    if (!board) {
        pio_sm_put(pio1, 0, 254);
        pio_sm_exec(pio1, 0, pio_encode_out(pio_y, 32));
    }
    auto conf = dma_channel_get_default_config(dma[0]);
    channel_config_set_ring(&conf, false, lead ? 13 : 10);
    channel_config_set_dreq(&conf, pio_get_dreq(pio1, 0, true));
    dma_channel_configure(dma[0], &conf, &pio1->txf[0], lead ? live : tx[board], UINT32_MAX, true);
    begin = last = last_data = time_us_32();
    max_pause = 0;
    pio_set_sm_mask_enabled(pio1, 6, true);
    busy_wait_us_32(5);
    if (!board || (lanes & (1u << board)))
        pio_sm_set_enabled(pio1, 0, true);
    reply("ARM rate=%u lanes=%u", hz, lanes);
}
static void __not_in_flash_func(service)() {
    if (!rate)
        return;
    uint now = time_us_32();
    if (now - last > max_pause)
        max_pause = now - last;
    last = now;
    for (int i = 0; i < 2; i++) {
        Stream &s = stream[i];
        auto data = samples[i];
        uint end = ~dma_channel_hw_addr(dma[i + 1])->transfer_count & ~7u;
        uint level = end - s.read;
        if (!level)
            continue;
        last_data = now;
        if (level > s.peak)
            s.peak = level;
        if (level >= count) {
            s.miss += level / 8;
            s.read = end;
            continue;
        }
        while (s.read != end) {
            auto p = &data[s.read & mask];
            s.read += 8;
            if (!(active & (1u << s.peer)))
                continue;
            uint seq = p[0] & 31;
            auto ref = tx[s.peer][seq];
            if (seq != s.expected)
                ++s.seqerr;
            s.expected = (seq + 1) & 31;
            ++s.frames;
            uint w = 0;
            uint index = s.read / 8 - 1;
            const uint limit = lead ? 4 : 8;
            while (w < limit && p[w] == ref[w])
                ++w;
            if (lead) {
                if (!board && !i) {
                    const uint future = index + stamps::depth;
                    schedule(future, future, tx[0][future & 31][2]);
                }
                if (w == limit) {
                    const uint stamp = p[4], event = p[5];
                    const uint want_event = stamp == stamps::none ? 0 : tx[0][stamp & 31][2];
                    if (event != want_event)
                        w = 5;
                    else if (p[6] != ref[6])
                        w = 6;
                    else if (p[7] != codec.checksum(s.peer, seq, stamp, event))
                        w = 7;
                    else {
                        w = 8;
                        responses[i].receive(index, s.peer ? lead : 0, stamp, event);
                        if (board && !s.peer && stamp == index)
                            schedule(index + lead, stamp, p[2]);
                    }
                }
            }
            if (w != 8) {
                if (!s.bad) {
                    s.first = (s.frames - 1) * 8 + w;
                    s.got = p[w];
                    s.want = lead && w == 7   ? codec.checksum(s.peer, seq, p[4], p[5])
                             : lead && w == 5 ? (p[4] == stamps::none ? 0 : tx[0][p[4] & 31][2])
                                              : ref[w];
                }
                ++s.bad;
            } else {
                if (record && s.peer == 2 && (length || !seq)) {
                    phrase[length++] = {p[1], p[2]};
                    if (length == 2048)
                        record = false;
                }
                s.on += seq == 0;
                s.off += seq == 7;
                s.cc += seq > 0 && seq < 7;
            }
        }
    }
    if (beat && stream[0].frames - last_beat >= rate / 2) {
        last_beat = stream[0].frames;
        panel::light((last_beat / (rate / 2)) % 22, 'G');
    }
    if (board && now - last_data > (stream[0].read ? 20000u : 3000000u))
        stop();
}
static void stats() {
    char pair[2][210];
    for (int i = 0; i < 2; ++i) {
        auto &s = stream[i];
        snprintf(pair[i], sizeof pair[i],
                 "%c frames=%u bad=%u seq=%u lost=%u peak=%u first=%u:%08x/%08x midi=%u/%u/%u", 'A' + s.peer,
                 s.frames, s.bad, s.seqerr, s.miss, s.peak / 8, s.first, s.got, s.want, s.on, s.off, s.cc);
    }
    reply("TDM hz=%u since_us=%u pause=%u fifo=%08x %s %s", rate, last - begin, max_pause, pio1->fdebug,
          pair[0], pair[1]);
}
} // namespace tdm
