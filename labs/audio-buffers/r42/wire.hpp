#pragma once
#include <cstdint>
#include <cstring>

// Fixed 48 kHz, eight 32-bit words. Packet serial and length are repeated
// so a whole missing or duplicated frame is visible even on silent pages.
namespace update42 {
constexpr unsigned Words = 8, PerFrame = 24, MaxBytes = 4103;
constexpr unsigned frames(unsigned bytes) { return (bytes + PerFrame - 1) / PerFrame; }
constexpr unsigned MaxFrames = frames(MaxBytes), MaxWords = MaxFrames * Words;
constexpr unsigned ReceiptBytes = 48, ReceiptWords = 16;
constexpr uint32_t Data = 0xd4000000, Receipt = 0xd5000000;
enum class Fault { None, Lost, Duplicate, Corrupt, Clock, Suppress, Exhaust };
constexpr unsigned B = 1, C = 2;
using Handler = void (*)(uint8_t *, unsigned);

inline uint16_t crc16(const uint8_t *p, unsigned n) {
    uint16_t c = 0xffff;
    while (n--) {
        c ^= uint16_t(*p++) << 8;
        for (unsigned j = 0; j < 8; ++j)
            c = (c & 0x8000) ? (c << 1) ^ 0x1021 : c << 1;
    }
    return c;
}
inline void seal(uint8_t *p, unsigned n) {
    uint16_t c = crc16(p, n - 2);
    p[n - 2] = c >> 8;
    p[n - 1] = c;
}
inline uint16_t seq(const uint8_t *p) { return unsigned(p[0]) * 256 + p[1]; }
inline unsigned encode(uint32_t *out, unsigned route, uint32_t kind, const uint8_t *p, unsigned len) {
    unsigned count = frames(len);
    for (unsigned i = 0; i < count; ++i) {
        auto *f = out + i * Words;
        f[0] = kind | (route << 16) | (count << 8) | i;
        f[1] = (unsigned(seq(p)) << 16) | len;
        unsigned rem = len - PerFrame * i;
        memset(f + 2, 0, PerFrame);
        memcpy(f + 2, p + i * PerFrame, rem < PerFrame ? rem : PerFrame);
    }
    return count * Words;
}
inline unsigned inject(uint32_t *p, unsigned words, Fault fault) {
    if (fault == Fault::Clock)
        return 3 * Words + 5; // stop after bit 159 of frame four
    if (fault == Fault::Lost) {
        memmove(p + 2 * Words, p + 3 * Words, (words - 3 * Words) * 4);
        return words - Words;
    }
    if (fault == Fault::Duplicate)
        memcpy(p + 2 * Words, p + Words, Words * 4);
    if (fault == Fault::Corrupt)
        p[2 * Words + 4] ^= 1u << 17;
    return words;
}
inline const char *decode(const uint32_t *p, unsigned words, unsigned route, uint32_t kind, uint8_t *out,
                          unsigned cap) {
    if (words < Words || words % Words)
        return "CUT";
    unsigned len = p[1] & 0xffffu;
    if (len < 5 || len > cap)
        return "SIZE";
    unsigned count = frames(len);
    if (words != count * Words)
        return "MISSING";
    for (unsigned i = 0; i < count; ++i) {
        auto *f = p + i * Words;
        if (f[0] != (kind | (route << 16) | (count << 8) | i) || f[1] != p[1])
            return "FRAME";
        unsigned rem = len - i * PerFrame;
        memcpy(out + i * PerFrame, f + 2, rem < PerFrame ? rem : PerFrame);
        for (unsigned j = rem; j < PerFrame; ++j)
            if (reinterpret_cast<const uint8_t *>(f + 2)[j])
                return "PADDING";
    }
    if (seq(out) != (p[1] >> 16) || crc16(out, len))
        return "CRC";
    return nullptr;
}
inline void put16(uint8_t *p, unsigned v) {
    p[0] = v >> 8;
    p[1] = v;
}
inline void receipt(uint32_t *out, unsigned role, unsigned serial, unsigned words, unsigned dest,
                    unsigned check, const char *status) {
    uint8_t answer[ReceiptBytes]{};
    put16(answer, serial);
    put16(answer + 2, words);
    put16(answer + 4, dest);
    put16(answer + 6, check);
    strncpy(reinterpret_cast<char *>(answer + 8), status, ReceiptBytes - 11);
    seal(answer, ReceiptBytes);
    encode(out, role, Receipt, answer, sizeof answer);
}
inline const char *readReceipt(const uint32_t *p, unsigned role, uint8_t *r, unsigned serial, unsigned dest) {
    if (decode(p, ReceiptWords, role, Receipt, r, ReceiptBytes) || seq(r) != serial ||
        (p[1] & 0xffff) != ReceiptBytes || seq(r + 4) != dest || r[ReceiptBytes - 3])
        return nullptr;
    return reinterpret_cast<const char *>(r + 8);
}

void init(unsigned role, Handler handle);
void poll();
bool capture(const char *text);
bool injectCommand(const char *cmd);
void send(unsigned dest, const uint8_t *p, unsigned len, bool control, Fault fault = Fault::None);
} // namespace update42
