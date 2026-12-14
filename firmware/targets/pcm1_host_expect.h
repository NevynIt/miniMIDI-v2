#ifndef PCM1_TARGET_HOST_EXPECT_H
#define PCM1_TARGET_HOST_EXPECT_H

/* Exact byte oracle for the joined fake run. No Device private state and no USB I/O. */
#include "pcm1.h"
#include "oracle.h"
#include <stddef.h>
#include <string.h>

typedef struct { uint32_t w[O_WORDS]; } pcm1_readback;

static uint32_t p1_le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint64_t p1_uptime(const pcm1_readback *r) {
    return (uint64_t)r->w[O_uptimeUsLo] | (uint64_t)r->w[O_uptimeUsHi] << 32;
}

static bool p1_decode(const uint8_t *raw, size_t n, unsigned tag, pcm1_readback *r) {
    _Static_assert(P1_SNAP_BYTES == O_WORDS * 4, "frozen snapshot geometry");
    if (n != P1_SNAP_BYTES) return false;
    for (unsigned i = 0; i < O_WORDS; ++i) r->w[i] = p1_le32(raw + 4 * i);
    return r->w[O_magic4] == UINT32_C(0x31533150) &&
           r->w[O_challenge16] == tag && tag && tag <= UINT16_MAX &&
           r->w[O_effectiveConfig] == 1 && !r->w[O_reserved0] && !r->w[O_reserved1];
}

static bool p1_later(const pcm1_readback *a, const pcm1_readback *b) {
    return p1_uptime(a) < p1_uptime(b) &&
           a->w[O_mountSeq] == b->w[O_mountSeq] &&
           a->w[O_busResetSeq] == b->w[O_busResetSeq] &&
           a->w[O_eventOrdinal] <= b->w[O_eventOrdinal];
}

static bool p1_clean(const pcm1_readback *r) {
    return !r->w[O_faultBits] && !r->w[O_nAmbiguous] && !r->w[O_lateOldEvents] &&
           !r->w[O_nProvenCancel] && !r->w[O_cancelAckTicket];
}

static unsigned p1_sample0(const uint8_t *packet) {
    return (unsigned)packet[0] | (unsigned)packet[1] << 8;
}

static bool p1_packet_is(const uint8_t *got, size_t n, unsigned epoch, unsigned p) {
    const uint8_t *samples;
    if (epoch == 1) samples = p < P1_BURST ? o_burst1 + P1_PACKET * p : o_p64_1;
    else if (epoch == 2) samples = p < P1_BURST ? o_burst2 + P1_PACKET * p : o_p64_2;
    else return false;
    return p <= P1_BURST && n == P1_PACKET && memcmp(got, samples, P1_PACKET) == 0;
}

static bool p1_first(const pcm1_readback *r, unsigned epoch, bool consumed) {
    const uint32_t *w = r->w;
    const uint8_t *expected = epoch == 1 ? o_burst1 : o_burst2;
    if (!w[O_activeStartOrd] || w[O_firstArmOrd] <= w[O_activeStartOrd] ||
        !w[O_firstTicket] || w[O_firstEpoch] != epoch || w[O_firstP] ||
        w[O_firstLen] != P1_PACKET || w[O_firstSampleBits] != p1_sample0(expected))
        return false;
    if (!consumed) return !w[O_firstIrqTicket] && !w[O_firstConsumedTicket];
    return w[O_firstIrqTicket] == w[O_firstTicket] &&
           w[O_firstConsumedTicket] == w[O_firstTicket] &&
           w[O_firstArmOrd] < w[O_firstIrqOrd] &&
           w[O_firstIrqOrd] < w[O_firstConsumedOrd] &&
           w[O_firstConsumedOrd] <= w[O_eventOrdinal];
}

static bool p1_bank0(const uint32_t *bank, unsigned epoch, unsigned packet) {
    return bank[0] && bank[1] == epoch && bank[2] == packet && !bank[3] &&
           bank[4] == P1_PACKET && (bank[5] & UINT32_C(0x87ff)) == UINT32_C(0x8460) &&
           bank[6] == 1 && !bank[7];
}

static bool p1_armed_pre_stop(const pcm1_readback *r, unsigned epoch) {
    const uint32_t *w = r->w;
    return p1_clean(r) && w[O_asAlt] == 1 && w[O_lastEpoch] == epoch &&
           w[O_nArm] == 65 && w[O_preloadCount] == 65 &&
           w[O_nHwComplete] == 64 && w[O_nSwConsumed] == 64 && !w[O_nQueuedRefs] &&
           w[O_lastIrqTicket] && w[O_lastIrqTicket] == w[O_lastConsumedTicket] &&
           w[O_lastConsumedTicket] < w[O_live_ticket] &&
           p1_first(r, epoch, true) && p1_bank0(w + O_live_ticket, epoch, 64);
}

static bool p1_blocked_stop(const pcm1_readback *pre, const pcm1_readback *stop) {
    const uint32_t *a = pre->w, *b = stop->w;
    return p1_later(pre, stop) && p1_clean(stop) && !b[O_asAlt] &&
           b[O_lastStopDisposition] == P1_RETIRE_BLOCKED &&
           b[O_lastStopEpoch] == a[O_lastEpoch] && b[O_lastEpoch] == a[O_lastEpoch] &&
           memcmp(a + O_live_ticket, b + O_stopEntry_ticket, 8 * sizeof a[0]) == 0 &&
           b[O_stopEntryOrd] > a[O_firstConsumedOrd] &&
           b[O_stopEntryOrd] < b[O_fenceOrd] && b[O_fenceOrd] <= b[O_eventOrdinal] &&
           b[O_stopHwOwnedMask] == 1 && !b[O_stopRefsAtEntry] &&
           (b[O_fenceOwnedMask] || b[O_fenceBufStatus] || b[O_fenceOldRefs]) &&
           !b[O_terminalTicket] && !b[O_terminalIrqTicket] && !b[O_terminalConsumedTicket] &&
           b[O_nArm] == a[O_nArm] && b[O_preloadCount] == a[O_preloadCount] &&
           b[O_nHwComplete] == a[O_nHwComplete] && b[O_nSwConsumed] == a[O_nSwConsumed] &&
           b[O_activeStartOrd] == a[O_activeStartOrd];
}

static bool p1_refused_restart(const pcm1_readback *stopped, const pcm1_readback *after) {
    const uint32_t *a = stopped->w, *b = after->w;
    return p1_later(stopped, after) && p1_clean(after) && !b[O_asAlt] &&
           b[O_lastStopDisposition] == P1_RETIRE_BLOCKED &&
           b[O_lastEpoch] == a[O_lastEpoch] && b[O_lastStopEpoch] == a[O_lastStopEpoch] &&
           b[O_nArm] == a[O_nArm] && b[O_activeStartOrd] == a[O_activeStartOrd] &&
           b[O_preloadCount] == a[O_preloadCount] &&
           b[O_firstTicket] == a[O_firstTicket] &&
           b[O_refusedOpenCount] == a[O_refusedOpenCount] + 1 &&
           memcmp(a + O_stopEntry_ticket, b + O_stopEntry_ticket,
                  (O_cancelAckTicket - O_stopEntry_ticket + 1) * sizeof a[0]) == 0;
}

#endif
