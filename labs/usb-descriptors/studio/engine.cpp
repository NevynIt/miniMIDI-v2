// Fixed16 DSP-VM, stock stereo USB, two independent post-fader sends.
#include "live.hpp"
#include "dsp/rack.hpp"
#include "vm/src/space.hpp"
#include "kit.hpp"
#include "fx.hpp"
#include "loader.hpp"
#include "mixer.hpp"
namespace {
constexpr uint8_t normal[] =
    {
#include "BAND.TXT.inc"
},
                  glass[] = {
#include "GLASS.TXT.inc"
};
dsp::Rack rack(engine::rate);
band::Kit kit;
dsp::Space spaceY;
int poles[2];
uint32_t panelWord, knobs[2];
unsigned volume[2], program[2], depth[2], colour[2];
constexpr uint8_t presets[][4] = {{66, 74, 85, 5},  {12, 32, 1, 1},   {115, 113, 120, 63},
                                  {37, 88, 7, 18},  {20, 46, 85, 18}, {96, 27, 118, 100},
                                  {11, 116, 14, 2}, {121, 97, 46, 36}};
constexpr int controls[] = {74, 71, 73, 72};
studio::Desk mixer;
// Publish the X delay feedback in the same revision as the desk and pan.
// CC12 uses the existing project's controller storage. Default 80/128 = 5/8.
constexpr unsigned deskWords = sizeof(mixer) / 4;
uint32_t version, words[deskWords + 1], params, feedback = 80;
static_assert(sizeof(mixer) == deskWords * 4);
__attribute__((section(".time_critical.studio_effect"))) void processBus(unsigned index, int16_t* data) {
    auto mode = mixer.buses[index * 2], amount = mixer.buses[index * 2 + 1];
    auto& space = index ? spaceY : dsp::space;
    static unsigned tail[2];
    bool connected = false;
    for (unsigned i = 0; i < 5 + index; i++)
        connected |= bool(mixer.audio[i] & (4u << index));
    if (connected)
        tail[index] = 2250; // 3 s of wet tails
    else if (tail[index])
        --tail[index];
    else
        mode = 0;
    space.select(mode);
    if (!mode || !amount) {
        std::fill_n(data, 64, 0);
        return;
    }
    if (mode == 4) {
        uint32_t cc = studio::get(params);
        if (cc & 128)
            band::custom.cc(74, cc & 127);
        if (cc & 32768)
            band::custom.cc(71, (cc >> 8) & 127);
        if (cc & 8388608)
            band::custom.cc(7, (cc >> 16) & 127);
        if (!band::custom.process(data)) {
            std::fill_n(data, 64, 0);
            return;
        }
    }
    int& pole = poles[index];
    for (int i = 0; i < 64; i++) {
        int sample = data[i];
        if (mode == 5) {
            pole += ((sample - pole) * 4096) >> 15;
            sample = pole;
        } else if (mode != 4)
            sample = space.process(sample, index ? 80 : feedback);
        data[i] = dsp::saturate((sample * int(amount)) >> 7);
    }
}
} // namespace
namespace studio {
void publish() {
    uint32_t local[sizeof(mixer) / 4];
    memcpy(local, &cfg.desk, sizeof local);
    auto n = get(version);
    put(version, n + 1);
    for (unsigned i = 0; i < std::size(local); i++)
        put(words[i], local[i]);
    put(words[deskWords], echoFeedback());
    put(version, n + 2);
}
void syncParams() {
    auto* c = cfg.fxKnobs;
    put(params, c[0] | c[1] << 8 | c[2] << 16);
}
void clearFx() {
    band::custom.clear();
    band::ids[3] = 0;
}
bool factory(unsigned bank) {
    std::destroy_at(&rack);
    std::construct_at(&rack, engine::rate);
    band::ids[0] = band::ids[1] = 0;
    return bank ? rack.loadPackage(glass) && rack.parts.size() == 6
                : rack.loadPackage(normal) && rack.parts.size() == 5;
}
} // namespace studio
bool band::load(const uint8_t* bytes, unsigned size, unsigned slot) {
    if (!install(rack, bytes, size, slot))
        return false;
    if (slot == 4) {
        std::copy_n(fxDefaults, 3, studio::cfg.fxKnobs);
        studio::syncParams();
    }
    return true;
}
uint32_t duet::panel() {
    return studio::get(panelWord);
}
uint32_t duet::fxState() {
    auto& d = studio::cfg.desk;
    return d.buses[0] | (d.buses[1] << 8) | ((d.audio[2] & 4) ? 65536 : 0);
}
void duet::fx(unsigned mode, unsigned wet) {
    using namespace studio;
    bus(0, mode, wet & 127);
    for (unsigned i = 0; i < 4; i++)
        audio(i, (cfg.desk.audio[i] & ~4u) | ((mode && (i < 2 || (wet & 256))) ? 4 : 0));
}
namespace engine {
static_assert(channels == 2 && ports == 2 && frames == 64 && sizeof(dsp::Sample) == 2);
uint32_t knobsFor(unsigned port) {
    return studio::get(knobs[port]);
}
bool init() {
    return rack.loadPackage(normal) && rack.parts.size() == 5 && band::init();
}
void reset() {
    rack.reset();
    kit = {};
    poles[0] = poles[1] = 0;
    dsp::space.select(0);
    spaceY.select(0);
    band::custom.reset();
    studio::put(panelWord, 0);
    for (unsigned p = 0; p < 2; p++) {
        program[p] = 0;
        volume[p] = 100;
        depth[p] = presets[p * 4][0];
        colour[p] = presets[p * 4][1];
    }
}
__attribute__((section(".time_critical.studio_audio"))) bool process(Input in, Output out, Events events) {
    using E = dsp::Event;
    E list[maxEvents * 4];
    unsigned count = 0;
    for (auto m : events) {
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
        unsigned p = m.port - 1;
        if (p > 1 || m.data1 > 127 || m.data2 > 127)
            continue;
        int ch = (m.status & 15) + 1;
        if (m.cin == 12 && m.data1 < 4) {
            program[p] = m.data1;
            auto preset = presets[4 * p + m.data1];
            depth[p] = preset[0];
            colour[p] = preset[1];
            for (int j = 0; j < 4; j++)
                list[count++] = {0, E::CC, m.port, ch, controls[j], preset[j]};
        } else if (m.cin == 11 && m.data1 == 7)
            volume[p] = m.data2;
        else if (m.cin == 11 || m.cin == 9 || m.cin == 8) {
            if (m.cin == 11 && m.data1 == 74)
                depth[p] = m.data2;
            if (m.cin == 11 && m.data1 == 71)
                colour[p] = m.data2;
            list[count++] = {0,       m.cin == 11 ? E::CC : m.cin == 9 && m.data2 ? E::On : E::Off,
                             m.port,  ch,
                             m.data1, m.data2};
        }
    }
    if (!rack.begin(frames, nullptr, {list, count}) || !rack.run())
        return false;
    int mix[2][frames] = {};
    unsigned info = program[0] | (program[1] << 4);
    for (auto& part : rack.parts) {
        if (part.disabled)
            return false;
        if (part.group < 0 || part.asleep)
            continue;
        info += 1u << (8 + 4 * part.group);
        auto data = part.vm->buffer(dsp::Output).data;
        for (int i = 0; i < frames; i++)
            mix[part.group][i] += data[i];
    }
    for (unsigned i = 0; i < 2; i++)
        studio::put(knobs[i], depth[i] | colour[i] << 8 | volume[i] << 16);
    studio::put(panelWord, info);
    // Single writer seqlock. Reuse the last complete desk on contention.
    static uint32_t revision;
    auto n = studio::get(version);
    if (!(n & 1) && n != revision) {
        uint32_t next[std::size(words)];
        for (unsigned i = 0; i < std::size(words); i++)
            next[i] = studio::get(words[i]);
        if (studio::get(version) == n) {
            memcpy(&mixer, next, sizeof mixer);
            feedback = next[deskWords];
            revision = n;
        }
    }
    int16_t lanes[5][frames], left[frames], right[frames];
    for (int i = 0; i < frames; ++i) {
        lanes[0][i] = in[i].sample[0];
        lanes[1][i] = in[i].sample[1];
        lanes[2][i] = dsp::saturate(mix[0][i] * int(volume[0]) >> 7);
        lanes[3][i] = dsp::saturate(mix[1][i] * int(volume[1]) >> 7);
        lanes[4][i] = dsp::saturate(kit.sample());
    }
    uint8_t routes[7];
    for (unsigned i = 0; i < 7; i++)
        routes[i] = mixer.audio[i];
    uint16_t peak[9];
    const int16_t* sources[] = {lanes[0], lanes[1], lanes[2], lanes[3], lanes[4]};
    // Stagger the nine meters. One full 64-sample window per row
    // every 12 ms keeps the display work bounded on coincident attacks.
    static unsigned meter;
    studio::mixBlock(sources, left, right, routes, mixer.strips, mixer.master, peak, processBus, meter);
    auto& value = studio::peaks[meter];
    studio::put(value, std::max<unsigned>(peak[meter], studio::get(value) * 247 / 256));
    if (++meter == 9)
        meter = 0;
    for (int i = 0; i < frames; i++) {
        out[i].sample[0] = left[i];
        out[i].sample[1] = right[i];
    }
    return true;
}
} // namespace engine
