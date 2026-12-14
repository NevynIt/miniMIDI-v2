#include "core.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", \
    __func__, __LINE__, #x); return false; } } while (0)

static uint32_t word(const mm_pcm1 *d, unsigned i)
{
    const uint8_t *p = d->reply + 4*i;
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 |
           (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}

static bool read_status(mm_pcm1 *d, uint16_t tag)
{
    CHECK(p1_snapshot(d, 0xc0, 0x50, tag, 1, 256));
    CHECK(memcmp(d->reply, "P1S1", 4) == 0 && word(d, P1_W_TAG) == tag &&
          word(d, P1_W_CONFIG) == 1 && word(d, P1_W_RESERVED_0) == 0 &&
          word(d, P1_W_RESERVED_1) == 0);
    return true;
}

static bool init(mm_pcm1 *d)
{
    CHECK(mm_pcm1_init(d));
    CHECK(!p1_snapshot(d, 0xc0, 0x50, 1, 1, 256));
    d->fake_us = UINT64_C(0x100000abc);
    p1_reset(d);
    p1_mount(d, true);
    return true;
}

static bool prime(mm_pcm1 *d, uint8_t packet[P1_PACKET])
{
    CHECK(p1_preload(d, packet));
    CHECK(p1_submit_allowed(d, 96, 96, false));
    const uint32_t ctrl = P1_CTRL_AVAIL | P1_CTRL_FULL | P1_PACKET;
    const uint16_t first = (uint16_t)(packet[0] | (uint16_t)packet[1]<<8);
    d->fake_hw.ctrl = ctrl;
    p1_arm(d, ctrl, 1, first);
    CHECK(d->words[P1_W_FAULT] == 0);
    return true;
}

static bool open_epoch(mm_pcm1 *d, uint8_t packet[P1_PACKET])
{
    CHECK(p1_set_begin(d, 0x01, 1, 1, 0) == P1_REQ_CLASS);
    d->fake_hw.flags = 1;
    d->fake_hw.iso = true;
    CHECK(prime(d, packet));
    p1_set_done(d, true);
    CHECK(d->words[P1_W_FAULT] == 0);
    return true;
}

static void irq_and_queue(mm_pcm1 *d, bool enqueue_success)
{
    d->fake_hw.ctrl = P1_PACKET;
    d->fake_hw.pending = true;
    p1_irq(d, d->fake_hw);
    d->fake_hw.pending = false;
    p1_queue_result(d, enqueue_success, true, P1_PACKET);
}

static bool match_samples(const uint8_t *buf, unsigned e, unsigned p)
{
    const unsigned band = e % 2 * 32768 + (e / 2) * 4096;
    for (unsigned i = 0; i < P1_SAMPLES; ++i) {
        const unsigned expected = band + ((p*P1_SAMPLES+i) % 4096);
        CHECK(buf[2*i] == expected % 256 && buf[2*i+1] == expected / 256);
    }
    return true;
}

static bool packet_burst(mm_pcm1 *d, unsigned epoch, bool emit)
{
    uint8_t packet[P1_PACKET];
    CHECK(open_epoch(d, packet));
    for (unsigned i = 0; i < P1_BURST; ++i) {
        CHECK(match_samples(packet, epoch, i));
        if (emit) CHECK(fwrite(packet, 1, sizeof(packet), stdout) == sizeof(packet));
        irq_and_queue(d, true);
        CHECK(p1_consume_begin(d, true, 96));
        CHECK(prime(d, packet)); /* actual class callback primes before it returns */
        p1_consume_end(d);
    }
    CHECK(match_samples(packet, epoch, P1_BURST));
    return true;
}

static bool check_wire(void)
{
    mm_pcm1 d;
    uint8_t out[14];
    CHECK(init(&d));
    CHECK(p1_clock_read(0xa1, 1, 0x0100, 0x1000, 4, out) == 4 &&
          memcmp(out, "\x80\xbb\0\0", 4) == 0);
    CHECK(p1_clock_read(0xa1, 1, 0x0100, 0x1000, 2, out) == 2 &&
          memcmp(out, "\x80\xbb", 2) == 0);
    CHECK(p1_clock_read(0xa1, 1, 0x0100, 0x1000, 0, out) == 0);
    CHECK(p1_clock_read(0xa1, 2, 0x0100, 0x1000, 65535, out) == 14 &&
          memcmp(out, "\1\0\x80\xbb\0\0\x80\xbb\0\0\0\0\0\0", 14) == 0);
    CHECK(p1_clock_read(0xa1, 1, 0x0200, 0x1000, 1, out) == 1 && out[0] == 1);
    CHECK(p1_clock_read(0x21, 1, 0x0100, 0x1000, 4, out) == SIZE_MAX);
    CHECK(p1_clock_read(0xa1, 2, 0x0200, 0x1000, 1, out) == SIZE_MAX);
    CHECK(p1_clock_read(0xa1, 1, 0x0101, 0x1000, 4, out) == SIZE_MAX);
    CHECK(p1_clock_read(0xa1, 1, 0x0100, 0x0001, 4, out) == SIZE_MAX);
    CHECK(!p1_snapshot(&d, 0x40, 0x50, 1, 1, 256));
    CHECK(!p1_snapshot(&d, 0xc0, 0x51, 1, 1, 256));
    CHECK(!p1_snapshot(&d, 0xc0, 0x50, 0, 1, 256));
    CHECK(!p1_snapshot(&d, 0xc0, 0x50, 1, 0, 256));
    CHECK(!p1_snapshot(&d, 0xc0, 0x50, 1, 1, 255));
    CHECK(p1_set_begin(&d, 0x81, 1, 1, 0) == P1_REQ_STALL);
    CHECK(p1_set_begin(&d, 0x01, 1, 0x0101, 0) == P1_REQ_STALL);
    CHECK(p1_set_begin(&d, 0x01, 1, 0, 0) == P1_REQ_STALL);
    CHECK(p1_set_begin(&d, 0x01, 2, 1, 0) == P1_REQ_STALL);
    CHECK(p1_set_begin(&d, 0x01, 1, 1, 1) == P1_REQ_STALL);
    CHECK(p1_set_begin(&d, 0x01, 0, 1, 0) == P1_REQ_ACK);
    CHECK(read_status(&d, 0xfedc));
    CHECK(word(&d, P1_W_TIME_LO) == 0xabc && word(&d, P1_W_TIME_HI) == 1 &&
          word(&d, P1_W_RESET) == 1 && word(&d, P1_W_MOUNT) == 1 &&
          word(&d, P1_W_EPOCH) == 0 && word(&d, P1_W_ALT) == 0 &&
          word(&d, P1_W_FAULT) == 0 && word(&d, P1_W_STOP) == P1_NEVER);
    unsigned total = 0;
    while (total < sizeof(p1_config_descriptor)) {
        const uint8_t n = p1_config_descriptor[total];
        CHECK(n && n <= sizeof(p1_config_descriptor) - total);
        total += n;
    }
    CHECK(total == 127 && p1_config_descriptor[2] == 127 &&
          p1_config_descriptor[3] == 0 && p1_device_descriptor[12] == 1 &&
          p1_device_descriptor[13] == 3);
    return true;
}

static bool write_snapshot(const mm_pcm1 *d)
{
    CHECK(fwrite(d->reply, 1, sizeof(d->reply), stdout) == sizeof(d->reply));
    return true;
}

static bool blocked_stop(bool emit_raw)
{
    mm_pcm1 d;
    CHECK(init(&d));
    if (emit_raw) CHECK(read_status(&d, 1) && write_snapshot(&d));
    CHECK(packet_burst(&d, 1, false));
    ++d.fake_us;
    CHECK(read_status(&d, 2));
    if (emit_raw) CHECK(write_snapshot(&d));
    CHECK(word(&d, P1_W_N_ARM) == 65 && word(&d, P1_W_N_HW) == 64 &&
          word(&d, P1_W_N_SW) == 64 && word(&d, P1_W_PRELOAD) == 65 &&
          word(&d, P1_W_REFS) == 0 && word(&d, P1_W_N_CANCEL) == 0);
    CHECK(word(&d, P1_W_FIRST_TICKET) == 1 && word(&d, P1_W_FIRST_LEN) == 96 &&
          word(&d, P1_W_FIRST_BITS) == 0x8000 && word(&d, P1_W_FIRST_IRQ) == 1 &&
          word(&d, P1_W_FIRST_SW) == 1 &&
          word(&d, P1_W_START_ORD) < word(&d, P1_W_FIRST_ARM_ORD) &&
          word(&d, P1_W_FIRST_ARM_ORD) < word(&d, P1_W_FIRST_IRQ_ORD) &&
          word(&d, P1_W_FIRST_IRQ_ORD) < word(&d, P1_W_FIRST_SW_ORD));
    CHECK(word(&d, P1_W_LIVE) == 65 && word(&d, P1_W_LIVE+2) == 64 &&
          word(&d, P1_W_LIVE+5) == 0x8460 && word(&d, P1_W_LIVE+6) == 1);
    if (!emit_raw) CHECK(p1_set_begin(&d, 1, 1, 1, 0) == P1_REQ_STALL);
    CHECK(p1_set_begin(&d, 1, 0, 1, 0) == P1_REQ_CLASS);
    p1_set_done(&d, true);
    ++d.fake_us;
    mm_pcm1_service(&d);
    CHECK(read_status(&d, 3));
    if (emit_raw) CHECK(write_snapshot(&d));
    CHECK(word(&d, P1_W_STOP) == P1_RETIRE_BLOCKED && word(&d, P1_W_ENTRY) == 65 &&
          word(&d, P1_W_STOP_OWN) == 1 && word(&d, P1_W_FENCE_OWN) == 1 &&
          word(&d, P1_W_TERMINAL) == 0 && word(&d, P1_W_CANCEL_ACK) == 0 &&
          word(&d, P1_W_ALT) == 0 && word(&d, P1_W_FAULT) == 0);
    const uint32_t stop_ord = word(&d, P1_W_STOP_ORD), start_ord = word(&d, P1_W_START_ORD);
    CHECK(p1_set_begin(&d, 1, 0, 1, 0) == P1_REQ_ACK);
    CHECK(p1_set_begin(&d, 1, 1, 1, 0) == P1_REQ_STALL);
    ++d.fake_us;
    CHECK(read_status(&d, 4));
    if (emit_raw) CHECK(write_snapshot(&d));
    CHECK(word(&d, P1_W_REFUSE) == (emit_raw ? 1u : 2u) && word(&d, P1_W_STOP_ORD) == stop_ord &&
          word(&d, P1_W_START_ORD) == start_ord && word(&d, P1_W_EPOCH) == 1 &&
          word(&d, P1_W_N_ARM) == 65 && word(&d, P1_W_ALT) == 0);
    irq_and_queue(&d, true);
    CHECK(!p1_consume_begin(&d, true, 96));
    p1_consume_end(&d);
    CHECK(read_status(&d, 5));
    CHECK(word(&d, P1_W_STOP) == P1_RETIRE_BLOCKED && word(&d, P1_W_LATE) == 1 &&
          word(&d, P1_W_FAULT) == P1_F_LATE && word(&d, P1_W_N_ARM) == 65);
    return true;
}

static bool proved_terminal(void)
{
    mm_pcm1 d;
    uint8_t packet[P1_PACKET];
    CHECK(init(&d) && open_epoch(&d, packet));
    CHECK(p1_set_begin(&d, 1, 0, 1, 0) == P1_REQ_CLASS);
    p1_set_done(&d, true);
    irq_and_queue(&d, true);
    mm_pcm1_service(&d);
    CHECK(read_status(&d, 10) && word(&d, P1_W_STOP) == P1_PENDING &&
          word(&d, P1_W_REFS) == 1);
    CHECK(p1_set_begin(&d, 1, 1, 1, 0) == P1_REQ_STALL);
    CHECK(!p1_consume_begin(&d, true, 96)); /* stopped completion cannot prime */
    mm_pcm1_service(&d);
    CHECK(read_status(&d, 11) && word(&d, P1_W_STOP) == P1_PENDING &&
          word(&d, P1_W_REFS) == 1);
    p1_consume_end(&d);
    mm_pcm1_service(&d);
    CHECK(read_status(&d, 12) && word(&d, P1_W_STOP) == P1_COMPLETED &&
          word(&d, P1_W_TERMINAL) == 1 && word(&d, P1_W_TERMINAL_IRQ) == 1 &&
          word(&d, P1_W_TERMINAL_SW) == 1 && word(&d, P1_W_N_CANCEL) == 0 &&
          word(&d, P1_W_FENCE_OWN) == 0 && word(&d, P1_W_FENCE_REFS) == 0 &&
          word(&d, P1_W_FENCE_STATUS) == 0);
    CHECK(open_epoch(&d, packet) && match_samples(packet, 2, 0));
    CHECK(read_status(&d, 13) && word(&d, P1_W_EPOCH) == 2 &&
          word(&d, P1_W_FIRST_TICKET) == 2 && word(&d, P1_W_FIRST_BITS) == 0x1000 &&
          word(&d, P1_W_FENCE_ORD) < word(&d, P1_W_START_ORD) &&
          word(&d, P1_W_START_ORD) < word(&d, P1_W_FIRST_ARM_ORD) &&
          word(&d, P1_W_TERMINAL) == 1 && word(&d, P1_W_N_ARM) == 1);
    return true;
}

static bool missing_ownership(void)
{
    mm_pcm1 d;
    uint8_t packet[P1_PACKET];
    CHECK(init(&d) && open_epoch(&d, packet));
    irq_and_queue(&d, true);
    CHECK(p1_consume_begin(&d, true, 96));
    p1_consume_end(&d); /* fake fixture: no one primes before stop */
    CHECK(p1_set_begin(&d, 1, 0, 1, 0) == P1_REQ_CLASS);
    p1_set_done(&d, true);
    mm_pcm1_service(&d);
    CHECK(read_status(&d, 20) && word(&d, P1_W_STOP) == P1_QUIESCENT &&
          word(&d, P1_W_ENTRY) == 0 && word(&d, P1_W_TERMINAL) == 0);

    CHECK(open_epoch(&d, packet));
    CHECK(p1_set_begin(&d, 1, 0, 1, 0) == P1_REQ_CLASS);
    p1_set_done(&d, true);
    irq_and_queue(&d, false); /* hardware status reported, queue rejected */
    mm_pcm1_service(&d);
    CHECK(read_status(&d, 21) && word(&d, P1_W_STOP) == P1_RETIRE_BLOCKED &&
          word(&d, P1_W_FAULT) == P1_F_QUEUE && word(&d, P1_W_N_HW) == 0 &&
          word(&d, P1_W_TERMINAL) == 0 && word(&d, P1_W_AMBIG) == 1);
    CHECK(p1_set_begin(&d, 1, 1, 1, 0) == P1_REQ_STALL);
    p1_reset(&d);
    p1_mount(&d, true);
    CHECK(read_status(&d, 22) && word(&d, P1_W_FAULT) == (P1_F_QUEUE | P1_F_RESET) &&
          word(&d, P1_W_RESET) == 2 && word(&d, P1_W_MOUNT) == 2);
    return true;
}

static bool unobservable_timeout(void)
{
    mm_pcm1 d;
    uint8_t packet[P1_PACKET];
    CHECK(init(&d) && open_epoch(&d, packet));
    d.fake_hw.ctrl = 0; /* no observed ownership and no matched disposition */
    CHECK(p1_set_begin(&d, 1, 0, 1, 0) == P1_REQ_CLASS);
    p1_set_done(&d, true);
    d.fake_us += 249999;
    mm_pcm1_service(&d);
    CHECK(read_status(&d, 30) && word(&d, P1_W_STOP) == P1_PENDING);
    ++d.fake_us;
    mm_pcm1_service(&d);
    CHECK(read_status(&d, 31) && word(&d, P1_W_STOP) == P1_RETIRE_BLOCKED &&
          word(&d, P1_W_ENTRY) == 0 && word(&d, P1_W_TERMINAL) == 0 &&
          word(&d, P1_W_N_ARM) == 1 && word(&d, P1_W_N_HW) == 0);
    CHECK(p1_set_begin(&d, 1, 1, 1, 0) == P1_REQ_STALL);
    return true;
}

static bool emit(unsigned epoch)
{
    mm_pcm1 d;
    CHECK(epoch && epoch <= 15 && init(&d));
    d.words[P1_W_EPOCH] = epoch - 1; /* isolated byte-oracle fixture only */
    return packet_burst(&d, epoch, true);
}

static int emit_clock(const char *which)
{
    uint8_t bytes[14], req;
    uint16_t value, length;
    if (strcmp(which, "cur") == 0) {
        req = 1; value = 0x0100; length = 4;
    } else if (strcmp(which, "range") == 0) {
        req = 2; value = 0x0100; length = 14;
    } else if (strcmp(which, "valid") == 0) {
        req = 1; value = 0x0200; length = 1;
    } else {
        return 1;
    }
    const size_t n = p1_clock_read(0xa1, req, value, 0x1000, length, bytes);
    return n == length && fwrite(bytes, 1, n, stdout) == n ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--device") == 0)
        return fwrite(p1_device_descriptor, 1, 18, stdout) == 18 ? 0 : 1;
    if (argc == 2 && strcmp(argv[1], "--config") == 0)
        return fwrite(p1_config_descriptor, 1, 127, stdout) == 127 ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--burst") == 0) {
        char *end;
        const unsigned long e = strtoul(argv[2], &end, 10);
        return !*end && e <= 15 && emit((unsigned)e) ? 0 : 1;
    }
    if (argc == 3 && strcmp(argv[1], "--clock") == 0)
        return emit_clock(argv[2]);
    if (argc == 2 && strcmp(argv[1], "--stop-blocked") == 0)
        return blocked_stop(true) ? 0 : 1;
    if (argc != 1 || !check_wire() || !blocked_stop(false) || !proved_terminal() ||
        !missing_ownership() || !unobservable_timeout()) return 1;
    puts("PASS: PCM1 Device descriptor/control, exact bursts and accounted stop (host fake)");
    return 0;
}
