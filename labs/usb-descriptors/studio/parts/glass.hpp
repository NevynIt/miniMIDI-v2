#pragma once
#include <cstdint>

namespace studio {
void emit(unsigned row, unsigned status, unsigned a, unsigned b);
void controller(unsigned port, unsigned cc, unsigned value);

// Glass Tide's eight bars, before Harmony. Exactly 128 ms per sixteenth.
// Only core 0 touches the score. start() plays the first attack immediately.
struct Glass {
    void start() {
        stop();
        playing = true;
        play();
    }

    void tick(unsigned ms) {
        if (!playing) return;
        while (ms >= period - elapsed) {
            ms -= period - elapsed;
            elapsed = 0;
            position = (position + 1) & 127;
            play();
        }
        elapsed += ms;
    }

    void lead() {
        playing = false;
        note(root);
        note(high);
    }
    void stop() {
        lead();
        position = elapsed = 0;
    }
    bool automatic() const { return playing; }
    unsigned section() const { return position >> 4; }
    unsigned step() const { return position; }

private:
    struct Bar { uint8_t key, minor, accent; };
    static constexpr Bar bars[] = {
        {48,0,105}, {45,1,94}, {41,0,109}, {43,0,91},
        {48,1,103}, {51,0,90}, {46,0,106}, {43,1,98}
    };
    static constexpr unsigned period = 128;
    unsigned position = 0, elapsed = 0;
    int root = -1, high = -1;
    bool playing = false;

    static void note(int& held, int pitch = -1, int velocity = 0) {
        if (held >= 0) emit(2, 0x80, held, 0);
        held = pitch;
        if (held >= 0) emit(2, 0x90, held, velocity);
    }
    void play() {
        const auto bar = section();
        const auto& b = bars[bar];
        switch (position & 15) {
        case 0:
            controller(1, 1, b.minor ? 127 : 0);
            note(root, b.key, b.accent);
            break;
        case 2: note(high, b.key + 7, 68); break;
        case 3: note(high); break;
        case 4:
            if (bar == 0 || bar == 4) controller(1, 1, b.minor ? 0 : 127);
            break;
        case 6: note(root); break;
        case 7: note(high, b.key + 12, 63); break;
        case 8: note(high); break;
        case 9: note(root, b.key, 83); break;
        case 11: note(root); break;
        case 12: note(high, b.key + (bar % 2 ? 7 : 12), 75); break;
        case 14: note(high); break;
        }
    }
};
} // namespace studio
