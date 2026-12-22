#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { ringSize = 16, blocks = 16000 };
typedef struct {
    uint8_t bytes[464];
    unsigned size, tag, crc, left, right;
} AudioPacket;
typedef struct {
    unsigned addr, mode, limit, lease, expired, muted, start, wait;
    unsigned t0, last, minGap, maxGap, misses, firstSof, lastSof;
    unsigned frames, tx, z, left, right, music, hash, underruns, dmaError;
    unsigned rx, bytes, minRx, maxRx, bad, firstBad, blank, lastBlank, shortRx, longRx, payloadMin, maxCost;
    unsigned produced, consumed, depth, minDepth;
} Iso;
extern volatile Iso iso;
void init_packets(void);
void publish(unsigned index, const int16_t* samples);
#ifdef __cplusplus
}
#endif
