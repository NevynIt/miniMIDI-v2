// Adapted from the DSP-VM lab's pico/rack_probe.cpp. Keep the actual VM external.
#include "engine.hpp"
#include "dsp/rack.hpp"
namespace engine {
namespace {
constexpr uint8_t package[] = {
#include "rack.inc"
};
dsp::Rack rack(rate);
bool panic;
bool used[channels];
} // namespace
bool init() {
    if (!rack.loadPackage(package))
        return false;
    for (int c = 0; c < channels; ++c) {
        used[c] = rack.inputBus[c] >= 0;
        for (auto& part : rack.parts)
            used[c] |= part.vm->program().inputs > c;
    }
    return true;
}
void reset() {
    panic = true;
}
bool process(Input in, Output out, Events midi) {
    using E = dsp::Event;
    E list[maxEvents + 1];
    int count = 0;
    if (panic) {
        list[count++] = {0, E::Panic};
        panic = false;
    }
    for (auto m : midi) {
        int type;
        if (m.cin == 8 || (m.cin == 9 && !m.data2))
            type = E::Off;
        else if (m.cin == 9)
            type = E::On;
        else if (m.cin == 11)
            type = E::CC;
        else
            continue;
        list[count++] = {0, type, m.port, 1 + (m.status & 15), m.data1, m.data2};
    }
    const float* lanes[dsp::Channels] = {};
    float input[channels][frames];
    for (int c = 0; c < channels; ++c)
        if (used[c]) {
            lanes[c] = input[c];
            for (int i = 0; i < frames; ++i)
                input[c][i] = in[i].sample[c] * (1.f / 32768.f);
        }
    if (!rack.begin(frames, lanes, {list, size_t(count)}) || !rack.run())
        return false;
    for (auto& part : rack.parts)
        if (part.disabled)
            return false;
    // Rack::output sums fixed16 tracks and parts in double. Q15 sums fit
    // losslessly in int32 here, avoiding software floating point on M0+.
    for (int c = 0; c < channels; ++c) {
        int32_t mix[frames] = {};
        if (rack.outputBus[c] >= 0)
            std::copy_n(rack.shared[rack.outputBus[c]].data(), frames, mix);
        for (auto& part : rack.parts) {
            int outputs = part.vm->program().outputs;
            int lane = outputs == 1 ? 0 : c;
            if (!part.mix || lane >= outputs)
                continue;
            auto data = part.vm->buffer(dsp::Output + lane).data;
            for (int i = 0; i < frames; ++i)
                mix[i] += data[i];
        }
        for (int i = 0; i < frames; ++i)
            out[i].sample[c] = dsp::saturate(mix[i]);
    }
    return true;
}
} // namespace engine
