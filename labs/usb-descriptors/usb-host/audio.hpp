#pragma once
#include "router.hpp"
#include <algorithm>
namespace bridge {
// A full-speed frame is 1 ms. Leave time for bus overhead, hub and MIDI.
constexpr unsigned budget = 960;
inline unsigned le24(Bytes b) {
    return b[0] | unsigned(b[1]) << 8 | unsigned(b[2]) << 16;
}
struct Mode {
    Format fmt{};
    Byte itf{}, alt{}, ep{}, protocol{}, feedback{}, feedbackSize{}, refresh{};
    unsigned maxBytes{}, rate{};
    bool programmable{}, async{}, failed{};
    unsigned stride() const { return fmt.width * fmt.channels; }
    unsigned reserve() const { return maxBytes + feedbackSize; }
    unsigned rank() const {
        return (rate == 48000 ? 0 : 100) + (fmt.channels == 2 ? 0 : fmt.channels == 1 ? 10 : 20) + fmt.width;
    }
};
struct Catalog {
    Mode modes[16]{};
    unsigned count{}, rejected{};
    Byte control{}, clock{};
    bool multipleClocks{};
    void scan(Bytes data) {
        Mode m{};
        bool as = false, ac = false, pcm = false;
        constexpr unsigned rates[] = {48000, 44100, 32000, 16000, 8000};
        unsigned allowed = 0;
        auto allow = [&](unsigned lo, unsigned hi) {
            for (unsigned k = 0; k < std::size(rates); k++)
                if (lo <= rates[k] && rates[k] <= hi)
                    allowed |= 1u << k;
        };
        auto finish = [&] {
            if (!as || !m.alt || !m.ep)
                return;
            auto f = m.fmt;
            if (!pcm || !f.channels || f.width < 2 || f.width > 4 || f.bits < 16 || f.bits > f.width * 8 ||
                m.maxBytes > 1023 || m.reserve() > budget || (m.async && !m.feedback)) {
                ++rejected;
                return;
            }
            unsigned old = count;
            for (unsigned k = 0; k < std::size(rates) && count < std::size(modes); k++) {
                if (!(allowed & (1u << k)))
                    continue;
                unsigned hz = rates[k];
                if (hz < 44100 && !(m.ep & 128))
                    continue;
                if (!m.protocol && !m.programmable && count > old)
                    break;
                if (m.stride() * ((hz + 999) / 1000 + (m.async && hz == 48000)) > m.maxBytes)
                    continue;
                m.rate = hz;
                modes[count++] = m;
            }
            if (count == old)
                ++rejected;
        };
        while (data.size() >= 2 && data[0] >= 2 && data[0] <= data.size()) {
            auto d = data.first(data[0]);
            data = data.subspan(d.size());
            if (d[1] == 4 && d.size() >= 9) {
                finish();
                m = {};
                pcm = false;
                allowed = 0;
                m.itf = d[2];
                m.alt = d[3];
                m.protocol = d[7];
                as = d[5] == 1 && d[6] == 2 && (d[7] == 0 || d[7] == 32);
                ac = d[5] == 1 && d[6] == 1 && d[7] == 32;
                if (ac)
                    control = d[2];
            } else if (ac && d[1] == 36 && d.size() >= 8 && d[2] == 10) {
                if (clock && clock != d[3])
                    multipleClocks = true;
                clock = d[3];
            } else if (as && d[1] == 36 && d.size() >= 3) {
                m.fmt.parse(m.protocol, d);
                if (m.protocol == 32) {
                    if (d[2] == 1 && d.size() >= 16)
                        pcm = d[5] == 1 && (d[6] & 1);
                    allowed = 3; // Confirm actual clock with GET_CUR.
                } else if (d[2] == 1 && d.size() >= 7)
                    pcm = d[5] == 1 && d[6] == 0;
                else if (d[2] == 2 && d.size() >= 8 && d[3] == 1) {
                    unsigned n = d[7];
                    if (!n && d.size() >= 14) {
                        auto lo = le24(d.subspan(8)), hi = le24(d.subspan(11));
                        allow(lo, hi);
                    }
                    for (unsigned k = 0; k < n && 11 + 3 * k <= d.size(); ++k) {
                        auto r = le24(d.subspan(8 + 3 * k));
                        allow(r, r);
                    }
                }
            } else if (as && d[1] == 5 && d.size() >= 7 && (d[3] & 3) == 1 && (d[2] & 15) && !(d[2] & 112)) {
                unsigned size = d[4] + 256 * d[5];
                if ((d[2] & 128) && size >= 3 && size <= 4 && ((d[3] & 48) == 16 || m.async)) {
                    m.feedback = d[2];
                    m.feedbackSize = size;
                    m.refresh = d.size() > 7 && d[7] ? std::min(9, int(d[7])) : 0;
                } else if (!(d[3] & 48) && d[6] == 1 && !m.ep) {
                    m.ep = d[2];
                    m.maxBytes = size;
                    m.async = !(m.ep & 128) && (d[3] & 12) == 4;
                }
            } else if (as && d[1] == 37 && d.size() >= 4 && !m.protocol)
                m.programmable = d[3] & 1;
        }
        if (data.empty())
            finish();
    }
    Mode* pick(const Mode* play = nullptr) {
        Mode* best = nullptr;
        for (unsigned i = 0; i < count; ++i) {
            auto& m = modes[i];
            if (m.failed || bool(m.ep & 128) != bool(play))
                continue;
            if (m.protocol == 32 && (!clock || multipleClocks))
                continue;
            if (play && ((m.protocol && m.rate != play->rate) || m.itf == play->itf ||
                         m.ep == play->feedback || m.reserve() + play->reserve() > budget))
                continue;
            auto cost = [&](const Mode& v) { return v.rank() + (play && v.rate != play->rate ? 500 : 0); };
            if (!best || cost(m) < cost(*best))
                best = &m;
        }
        return best;
    }
};
struct PacketClock {
    unsigned remainder{}, feedback{};
    bool adjust(const Mode& m, Bytes data) {
        if (data.size() != 3 && data.size() != 4)
            return false;
        unsigned v = le24(data);
        if (data.size() == 4)
            v = (v | (unsigned(data[3]) << 24)) >> 2;
        unsigned nominal = m.rate * 16384u / 1000;
        if (v + 8192 < nominal || v > nominal + 8192 || ((v + 16383) >> 14) * m.stride() > m.maxBytes)
            return false;
        feedback = v;
        return true;
    }
    unsigned frames(const Mode& m) {
        remainder += feedback ? feedback * 1000 : m.rate * 16384u;
        unsigned n = remainder / 16384000u;
        remainder %= 16384000u;
        return n;
    }
};
inline void pack(Byte* dst, const Format& f, int left, int right) {
    for (unsigned ch = 0; ch < f.channels; ++ch) {
        int x = f.channels == 1 ? (left + right) / 2 : ch == 0 ? left : ch == 1 ? right : 0;
        for (unsigned j = 2; j < f.width; ++j)
            *dst++ = 0;
        *dst++ = Byte(x);
        *dst++ = Byte(unsigned(x) >> 8);
    }
}
inline int16_t unpack(const Byte* src, const Format& f, unsigned ch) {
    auto p = src + (std::min(ch, f.channels - 1) + 1) * f.width;
    return int16_t(p[-2] + 256 * p[-1]);
}
} // namespace bridge
