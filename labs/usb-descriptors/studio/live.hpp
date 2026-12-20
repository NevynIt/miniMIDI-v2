#pragma once
#include "band.hpp"
#include "duet.hpp"
#include "transfer.hpp"
#include <cstdint>
#include <cstring>
namespace studio {
// All durable controls have one writer, the USB core. Audio reads a separate
// snapshot at block boundaries. No pointers or live notes in a project.
struct Desk {
    uint32_t audio[7] = {1, 2, 3, 3, 3, 3, 3}, strips[7] = {16484, 16484, 16484, 16484, 16484, 16484, 16484};
    uint32_t buses[4] = {1, 50, 2, 44}, master = 90;
};
struct Setup {
    Desk desk;
    uint32_t routes[11] = {33, 34, 4, 4, 4, 4, 2, 1, 2, 1, 10};
    uint32_t bank = 0, preset = 0, song = 1, minor = 0, arp = 0, program[2] = {}, fxKnobs[3] = {64, 64, 100};
    // Unset controllers use the program defaults.
    uint8_t cc[2][128]{};
};
struct Image {
    uint32_t size;
    uint8_t data[2048];
};
struct Session {
    Setup setup;
    Image programs[4];
    char script[1537];
};
inline Session session;
inline Setup& cfg = session.setup;
inline uint32_t peaks[9];
inline uint32_t get(const uint32_t& v) {
    return __atomic_load_n(&v, __ATOMIC_ACQUIRE);
}
inline void put(uint32_t& v, uint32_t n) {
    __atomic_store_n(&v, n, __ATOMIC_RELEASE);
}
struct Recipe {
    unsigned cover = 0, bpm = 0;
    bool chord = false;
    uint8_t roots[8] = {50, 46, 53, 48, 50, 46, 45, 50};
};
inline Recipe recipe;
inline unsigned setupCount, setupPeak;
inline bool arranged, legacyJob;
// Both cores and WASM use a six-event block budget. Program changes expand to
// four controls. A second attack also closes the batch.
inline bool fullBatch(const engine::Midi& m, unsigned count, unsigned& attacks) {
    if (m.port <= 2 && ((m.cin == 9 && m.data2) || m.cin == 12))
        ++attacks;
    return m.cin == 12 || attacks == 2 || count == 6;
}
inline unsigned echoFeedback() {
    return cfg.cc[0][12] ? cfg.cc[0][12] - 1 : 80;
}
inline unsigned actionCount, lastLane, lastValue, lastFrame;
void attachScore(bool);
void routeKeys(bool);
void arm();
void publish();
void wire(unsigned, unsigned);
void audio(unsigned, unsigned);
void bus(unsigned, unsigned, unsigned);
void controller(unsigned, unsigned, unsigned);
void emit(unsigned, unsigned, unsigned, unsigned);
bool control(const char*);
int read(const char*, unsigned);
void showStatus(uint32_t*);
void begin(unsigned preset, bool automatic);
void lead();
void configure();
void swapRoutes();
void restorePanel();
bool save(void*, unsigned&);
bool restore(const void*, unsigned);
bool factory(unsigned bank);
bool resetChord();
void clearFx();
void syncParams();
bool runBig(bool (*)());
bool script(const char*);
bool scripted();
bool manage(const char*, char*, unsigned, band::Transfer&, bool);
void workspace(void*);
bool boot();
unsigned bootState();
void cancel();
bool locked();
bool pauseEngine(bool);
} // namespace studio
