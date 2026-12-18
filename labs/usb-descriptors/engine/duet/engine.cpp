// USB adapter based on DSP-VM pico/usb/engine.cpp. One Rack, two source-filtered instruments.
#include "engine.hpp"
#include "duet.hpp"
#include "encoders.hpp"
#include "dsp/rack.hpp"
#include "vm/src/space.hpp"
#ifdef MM_ENSEMBLE
#include "band.hpp"
#include "kit.hpp"
#include "loader.hpp"
#endif
namespace {
#ifdef MM_ENSEMBLE
band::Kit kit;
int pole;
#endif
constexpr uint8_t package[] = {
#ifdef MM_ENSEMBLE
#include "BAND.TXT.inc"
#else
#include "duet.inc"
#endif
};
dsp::Rack rack(engine::rate);
uint32_t selected;
dsp::Sample prior[engine::frames];
uint32_t published, knobs[2];
int depth[2], colour[2];
int volume[2], program[2];
constexpr uint8_t presets[][4] = {{66, 74, 85, 5},  {12, 32, 1, 1},   {115, 113, 120, 63},
                                  {37, 88, 7, 18},  {20, 46, 85, 18}, {96, 27, 118, 100},
                                  {11, 116, 14, 2}, {121, 97, 46, 36}};
constexpr unsigned controls[] = {74, 71, 73, 72};
} // namespace
uint32_t duet::panel() {
    return __atomic_load_n(&published, __ATOMIC_ACQUIRE);
}
void duet::fx(unsigned mode, unsigned wet) {
    __atomic_store_n(&selected, mode | (wet << 8), __ATOMIC_RELEASE);
}
uint32_t duet::fxState() {
    return __atomic_load_n(&selected, __ATOMIC_ACQUIRE);
}
#ifdef MM_ENSEMBLE
namespace band {
static uint32_t matrix = 0xff9;
uint32_t audioMap() {
    return __atomic_load_n(&matrix, __ATOMIC_ACQUIRE);
}
void audioRoute(unsigned source, unsigned mask) {
    auto shift = 2 * source;
    __atomic_store_n(&matrix, (audioMap() & ~(3u << shift)) | (mask << shift), __ATOMIC_RELEASE);
}
bool load(const uint8_t* bytes, unsigned size, unsigned slot) {
    return install(rack, bytes, size, slot);
}
} // namespace band
#endif
namespace engine {
static_assert(channels == 2 && ports == 2);
uint32_t knobsFor(unsigned port) {
    return __atomic_load_n(&knobs[port], __ATOMIC_ACQUIRE);
}
bool init() {
#ifdef MM_ENSEMBLE
    return rack.loadPackage(package) && rack.parts.size() == 5 && band::init();
#else
    return rack.loadPackage(package) && rack.parts.size() == 5 && rack.parts.back().group < 0;
#endif
}
void reset() {
    rack.reset();
#ifdef MM_ENSEMBLE
    kit = {};
    pole = 0;
#endif
    std::fill_n(prior, frames, 0);
    dsp::space.select(0);
    __atomic_store_n(&published, 0, __ATOMIC_RELEASE);
    volume[0] = volume[1] = 100;
    program[0] = 0;
    program[1] = 4;
    for (unsigned p = 0; p < 2; ++p) {
        depth[p] = presets[4 * p][0];
        colour[p] = presets[4 * p][1];
    }
}
#ifdef MM_ENSEMBLE
__attribute__((section(".time_critical.ensemble_audio")))
#endif
bool process(Input in, Output out, Events midi) {
    using E = dsp::Event;
    E list[maxEvents * 4];
    unsigned count = 0;
    for (auto m : midi) {
#ifdef MM_ENSEMBLE
        if (m.port == 3) {
            if (m.cin == 9 && m.data2)
                kit.hit(m.data1, m.data2);
            continue;
        }
        if (m.port == 4) {
            kit = {};
            list[count++] = {0, E::Panic};
            continue;
        }
#endif
        int p = m.port - 1, ch = (m.status & 15) + 1;
        if (p < 0 || p >= 2 || m.data1 > 127 || m.data2 > 127)
            continue;
        if (!p && m.status == 0xbe && m.cin == 11 && m.data1 >= 48 && m.data1 <= 55) {
            unsigned k = m.data1 - 48;
            if (m.data2 == 0 || m.data2 == 64)
                continue;
            if (k == 3 || k == 7) {
                auto fx = duet::fxState();
                int mode = fx & 255, wet = (fx >> 8) & 127;
                if (k == 3) {
                    mode = duet::turn(k, mode, m.data2);
                    if (!wet && !(fx & duet::synthSend))
                        wet = 64;
                } else
                    wet = duet::turn(k, wet, m.data2);
                __atomic_store_n(&selected, duet::synthSend | unsigned(mode | (wet << 8)), __ATOMIC_RELEASE);
                continue;
            }
            p = k / 4;
            m.port = p + 1;
            if (k % 4 == 0) {
                m.cin = 12;
                m.data1 = duet::turn(k, program[p] - 4 * p, m.data2);
            } else {
                bool level = k % 4 == 2;
                m.data1 = level ? 7 : 74;
                m.data2 = duet::turn(k, level ? volume[p] : depth[p], m.data2);
            }
        }
        if (m.cin == 11 && m.data1 == 74)
            depth[p] = m.data2;
        if (m.cin == 11 && m.data1 == 71)
            colour[p] = m.data2;
        if (m.cin == 12) {
            if (m.data1 >= 4)
                continue;
            int id = program[p] = 4 * p + m.data1;
            depth[p] = presets[id][0];
            colour[p] = presets[id][1];
            for (unsigned j = 0; j < 4; ++j)
                list[count++] = {0, E::CC, m.port, ch, int(controls[j]), presets[id][j]};
        } else if (m.cin == 11 && m.data1 == 7)
            volume[p] = m.data2;
        else if (m.cin == 9 || m.cin == 8 || m.cin == 11)
            list[count++] = {0,       m.cin == 11 ? E::CC : m.cin == 9 && m.data2 ? E::On : E::Off,
                             m.port,  ch,
                             m.data1, m.data2};
    }
    auto fx = duet::fxState();
    dsp::space.select(fx & 255);
    dsp::Sample send[frames];
    const dsp::Sample* input[dsp::Channels] = {send};
    for (int i = 0; i < frames; ++i)
        send[i] = dsp::saturate((int(in[i].sample[0]) + in[i].sample[1]) / 2 +
                                ((fx & duet::synthSend) ? prior[i] : 0));
    if (!rack.begin(frames, nullptr, {list, count}, input) || !rack.run())
        return false;
    int mix[2][frames] = {};
    unsigned info = program[0] | ((program[1] - 4) << 4);
    for (auto& part : rack.parts) {
        if (part.disabled)
            return false;
        if (part.group < 0 || part.asleep)
            continue;
        info += 1u << (8 + 4 * part.group);
        auto* data = part.vm->buffer(dsp::Output).data;
        for (int i = 0; i < frames; ++i)
            mix[part.group][i] += data[i];
    }
    for (unsigned p = 0; p < 2; ++p)
        __atomic_store_n(&knobs[p], uint32_t(depth[p] | (colour[p] << 8) | (volume[p] << 16)),
                         __ATOMIC_RELEASE);
    __atomic_store_n(&published, info, __ATOMIC_RELEASE);
#ifndef MM_ENSEMBLE
    auto wet = rack.parts.back().vm->buffer(dsp::Output).data;
#else
    const auto routing = band::audioMap();
#endif
    for (int i = 0; i < frames; ++i) {
#ifdef MM_ENSEMBLE
        // Inline Duet's mono pole → Space send to leave SRAM for Harmony.
        pole += ((int(send[i]) - pole) * 15729 + 16384) >> 15;
        int drums = kit.sample();
        int effect = (int(dsp::space.process(pole)) * int((fx >> 8) & 127)) >> 7;
#else
        int effect = int(wet[i]) * int((fx >> 8) & 127) >> 7;
#endif
        int a = mix[0][i] * volume[0] >> 7, b = mix[1][i] * volume[1] >> 7;
        // The VM reads its inputs before the voices render. Feed the previous
        // dry block into Space, never the processed return.
        prior[i] = dsp::saturate((a + b) * 3 / 4);
#ifdef MM_ENSEMBLE
        for (unsigned c = 0; c < 2; c++) {
            unsigned lane = routing >> c;
            int sum = (lane & 1 ? in[i].sample[0] : 0) + (lane & 4 ? in[i].sample[1] : 0);
            if (lane & 16)
                sum += c && (routing & 48) == 48 ? a / 2 : a;
            if (lane & 64)
                sum += !c && (routing & 192) == 192 ? b / 2 : b;
            if (lane & 256)
                sum += drums;
            if (lane & 1024)
                sum += effect;
            out[i].sample[c] = dsp::saturate(sum);
        }
#else
        out[i].sample[0] = dsp::saturate(in[i].sample[0] + effect + a + b / 2);
        out[i].sample[1] = dsp::saturate(in[i].sample[1] + effect + b + a / 2);
#endif
    }
    return true;
}
} // namespace engine
