#pragma once
#include "band.hpp"
#include "dsp/rack.hpp"

// Called on the leased stack, while the audio core acknowledges a silent
// window. No VM is destroyed until every new voice has passed validation.
namespace band {
static uint32_t ids[4];
static studio::Fx custom;
static uint32_t fxDefaults[3];
uint32_t image(unsigned slot) {
    return ids[slot];
}
bool install(dsp::Rack& rack, const uint8_t* bytes, unsigned size, unsigned slot) {
    if (slot < 1 || slot > 4 || size < 12 || size > 2048)
        return false;
    auto decoded = dsp::load(bytes, size);
    if (!decoded)
        return false;
    auto& p = decoded.program;
    if (slot == 4) {
        // Keep exact assembly defaults until the first controller edit.
        uint32_t initial[3] = {};
        for (const auto& r : p.regs)
            if (r.kind == "param" && (r.cc == 74 || r.cc == 71 || r.cc == 7))
                initial[r.cc == 74   ? 0
                        : r.cc == 71 ? 1
                                     : 2] = unsigned(std::clamp(r.initial, 0., 1.) * 127 + .5);
        if (!custom.load(std::move(p)))
            return false;
        std::copy_n(initial, 3, fxDefaults);
    } else if (slot == 3) {
        if (p.inputs || p.outputs || p.midiInputs() != 1 || p.midiOutputs() != 1 || p.capacity > 64 ||
            p.entry("sample") >= 0)
            return false;
        unsigned data = 0;
        for (auto& b : p.buffers) {
            if (b.storage != dsp::Buffer::Private)
                return false;
            data += b.size;
        }
        if (data > 1024)
            return false;
        auto vm = std::make_unique<dsp::VM>(std::make_shared<const dsp::Program>(std::move(p)), 48000);
        if (vm->trace().fault != dsp::Fault::None)
            return false;
        replaceChord(vm.release());
    } else {
        const int group = slot - 1;
        const unsigned bus = slot + 2;
        if (p.inputs || p.outputs != 1 || p.midiInputs() || p.midiOutputs() || p.entry("attack") < 0 ||
            p.entry("release") < 0 || p.entry("sample") < 0)
            return false;
        unsigned data = 0;
        for (unsigned b = 0; b < dsp::Buffers; b++) {
            if (b == bus) {
                if (p.buffers[b].storage != dsp::Buffer::Shared || p.buffers[b].size != rack.shared[b].size())
                    return false;
            } else {
                if (p.buffers[b].storage != dsp::Buffer::Private)
                    return false;
                data += p.buffers[b].size;
            }
        }
        if (data > 128)
            return false;
        auto program = std::make_shared<const dsp::Program>(std::move(p));
        std::unique_ptr<dsp::VM> voices[6];
        if (group && rack.shared[bus].empty())
            return false;
        for (auto& part : rack.parts)
            if (part.group == group) {
                if (unsigned(part.voice) >= 6)
                    return false;
                auto& v = voices[part.voice];
                v = std::make_unique<dsp::VM>(program, 48000, true);
                if (!v->accelerated() || v->trace().fault != dsp::Fault::None)
                    return false;
                v->connect(bus, rack.shared[bus].data(), 3 * part.voice);
            }
        for (auto& part : rack.parts)
            if (part.group == group)
                part.vm.swap(voices[part.voice]);
    }
    uint32_t hash = 0;
    for (unsigned i = 0; i < 4; i++)
        hash |= uint32_t(bytes[size - 4 + i]) << (8 * i);
    ids[slot - 1] = hash;
    return true;
}
} // namespace band
