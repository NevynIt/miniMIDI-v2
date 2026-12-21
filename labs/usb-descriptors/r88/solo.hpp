#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include "dsp/midi.hpp"
#include "starter.hpp"
struct lua_State;
namespace starter {
inline Phase pitch(unsigned k) {
    static constexpr Phase data[] = {
#include "pitch.inc"
    };
    return data[k];
}
} // namespace starter

namespace r88 {
struct State {
    unsigned level = 96, revision = 0, voices = 0, frames = 0, received = 0;
};
struct Player {
    starter::Keys<starter::Compact, 4> keys{};
    State state;
    void change(unsigned n) {
        if (state.level != n) {
            state.level = n;
            ++state.revision;
        }
    }
    void event(dsp::Event e) {
        keys.apply(e);
        state.voices = keys.active();
    }
    void detach(bool bus) {
        // Port 1 is the physical MIDI cable, 2 is the on-drive keyboard.
        event({0, dsp::Event::Disconnect, bus ? 0 : 2, 0});
    }
    bool packet(const uint8_t bytes[4]) {
        unsigned cin = bytes[0];
        if ((cin != 8 && cin != 9 && cin != 11) || cin != (bytes[1] >> 4) || (bytes[2] | bytes[3]) >= 128)
            return false;
        int a = bytes[2], b = bytes[3];
        if (cin == 11 && a == 7)
            change(b);
        else
            event({0,
                   cin == 9   ? dsp::Event::On
                   : cin == 8 ? dsp::Event::Off
                              : dsp::Event::CC,
                   1, 1 + (bytes[1] & 15), a, b});
        ++state.received;
        return true;
    }
    void render(int16_t* mono);
};

struct Edit {
    enum Kind : uint8_t { Note, Level, Panic } kind;
    uint8_t a, b;
};
struct Work {
    State before;
    unsigned generation;
    char input[256];
    char output[192];
    Edit edits[16];
    unsigned count;
    void apply(Player& player) const;
};
struct Console {
    static constexpr unsigned limit = 28 * 1024;
    lua_State* vm{};
    Work* job{};
    size_t bytes{}, peak{};
    unsigned generation{}, used{}, level{};
    void run(Work& work);
    void close();
};
// Core 0 remains the only writer to the synth. Hand a bounded command and
// snapshot to core 1, then accept the edits only if its session is current.
struct Solo {
    Player player;
    Console shell;
    std::atomic<unsigned> generation{}, stage{};
    Work job{};
    void disconnect(bool bus) {
        generation = generation.load() + 1;
        player.detach(bus);
    }
    bool submit(const char* line);
    void worker();
    const char* collect();
};
} // namespace r88
