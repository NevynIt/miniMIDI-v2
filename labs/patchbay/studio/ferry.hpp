#pragma once
#include <cstdint>

namespace studio {
// Supplied by Studio. These are ingress rows, not USB port numbers.
void emit(unsigned row, unsigned status, unsigned key, unsigned velocity);
void wire(unsigned row, unsigned mask);
void audio(unsigned row, unsigned mask);
void bus(unsigned index, unsigned mode, unsigned level);

// Night Ferry from patchbay/pico/ferry.cpp. The same eight-bar score now
// drives the shared rack via T1 Call, T2 Reply, T3 Bass and T4 Drums.
// Core 0 owns this object. The host supplies elapsed milliseconds while playing.
struct Ferry {
    void start() {
        stop();
        position = age = 0;
        touring = true;
        apply(0);
    }
    void lead() { touring = false; }

    void scene(unsigned i) {
        if (i >= 4)
            return;
        stop(); // Release the old gate before replacing its cables.
        lead();
        apply(i);
    }

    void stop() {
        if (gate) {
            cue(false);
            gate = false;
        }
    }

    void tick(unsigned ms) {
        // 120 BPM. Attack at the start of the first elapsed millisecond.
        // Round the original 93.75 ms gate to 94 ms, never round the clock.
        while (ms) {
            if (!age) {
                cue(true);
                gate = true;
            }
            unsigned delta = 125u - age;
            if (delta > ms)
                delta = ms;
            ms -= delta;
            age += delta;
            if (gate && age >= 94)
                stop();
            if (age == 125) {
                age = 0;
                position = (position + 1) & 127;
                if (touring && !(position & 31))
                    apply(position >> 5);
            }
        }
    }
    bool automatic() const { return touring; }
    unsigned section() const { return part; }
    unsigned step() const { return position; }

  private:
    uint8_t position = 0, age = 0, part = 0;
    bool touring = false, gate = false;
    void apply(unsigned i) {
        // MIDI: A=1 B=2 Kit=4. Audio: L=1 R=2 X=4 Y=8.
        // A and B share the lead in Round trip. Its second reflection
        // travels from X to Y because Studio has no backward audio edges.
        struct Scene {
            uint8_t call, reply, a, b, kit, x, y, echo, room;
        };
        static constexpr Scene scenes[] = {
            {1, 2, 5, 2, 3, 2, 0, 94, 0},   // Departure
            {2, 1, 6, 1, 3, 1, 0, 110, 0},  // Crossing
            {1, 2, 4, 9, 0, 2, 2, 112, 52}, // Fog bank
            {3, 1, 1, 6, 3, 9, 2, 86, 88},  // Round trip
        };
        const Scene &s = scenes[i];
        part = uint8_t(i);
        wire(2, s.call);
        wire(3, s.reply);
        wire(4, 2);
        wire(5, 4);
        audio(2, s.a);
        audio(3, s.b);
        audio(4, s.kit);
        audio(5, s.x);
        audio(6, s.y);
        bus(0, 1, s.echo);
        bus(1, 2, s.room);
    }
    void cue(bool on) const {
        static constexpr uint8_t chords[][6] = {{38, 62, 65, 69, 72, 76},
                                                {34, 58, 62, 65, 69, 72},
                                                {41, 60, 64, 65, 69, 72},
                                                {36, 60, 64, 67, 72, 74}};
        static constexpr uint8_t call[] = {1, 0, 3, 0, 0, 4, 0, 5, 0, 0, 3, 0, 2, 0, 0, 0};
        static constexpr uint8_t reply[] = {0, 0, 0, 0, 1, 0, 2, 0, 3, 0, 0, 0, 0, 1, 0, 2};
        static constexpr int8_t bass[] = {0, -1, -1, 0, -1, -1, 12, -1, 0, -1, -1, 7, -1, -1, 12, -1};
        const unsigned i = position & 15;
        const auto *c = chords[(position >> 4) & 3];
        auto note = [on](unsigned row, unsigned pitch, unsigned velocity) {
            // Different channels keep the bass and melody independent on B.
            unsigned channel = row == 5 ? 9 : row - 2;
            emit(row, (on ? 0x90u : 0x80u) | channel, pitch, on ? velocity : 0);
        };
        if (call[i]) {
            const unsigned v = (i & 3) ? 81 : 98;
            note(2, c[call[i]], v);
            if (part == 2)
                note(2, c[call[i]] + 7, v);
        }
        if (reply[i])
            note(3, c[reply[i]] - 12, (i & 3) ? 69 : 88);
        if (bass[i] >= 0)
            note(4, c[0] + bass[i], i ? 80 : 102);
        if (i == 0 || i == 6 || i == 8 || i == 11)
            note(5, 36, i == 6 ? 73 : 107);
        if (i == 4 || i == 12)
            note(5, 38, 86);
        if (!(i & 1) || i == 15)
            note(5, 42, (i & 3) == 2 ? 84 : 52);
    }
};
} // namespace studio
