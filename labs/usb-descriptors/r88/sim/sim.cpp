#include "profile.hpp"
#include "solo.hpp"
#include <cassert>
#include <cstdio>
#include <new>
using namespace r88;
namespace {
Solo unit;
Mode mode = Mode::Studio;
Line<768> line;
int16_t audio[48];
char reply[224];
void restart(Ticket t, bool intentional) {
    unit.shell.close();
    unit.~Solo();
    new (&unit) Solo{};
    line.clear();
    mode = choose(t, intentional);
}
void command(const char* s) {
    auto c = parse(s, mode, true);
    if (c.reply) {
        strcpy(reply, c.reply);
        if (c.action == Action::Solo)
            restart(request, true);
        if (c.action == Action::Studio || c.action == Action::Restart)
            restart({}, true);
        return;
    }
    if (mode != Mode::Solo) {
        strcpy(reply, "Studio");
        return;
    }
    if (!strcmp(s, "status")) {
        auto st = unit.player.state;
        snprintf(reply, sizeof reply, "solo level=%u rev=%u voices=%u frames=%u midi=%u capture=0 errors=0",
                 st.level, st.revision, st.voices, st.frames, st.received);
        return;
    }
    if (!unit.submit(s)) {
        strcpy(reply, "ERR line");
        return;
    }
    unit.worker();
    strcpy(reply, unit.collect());
}
} // namespace
extern "C" {
void reset88() {
    restart({}, false);
}
int mode88() {
    return mode == Mode::Solo;
}
void detach88(int bus) {
    line.clear();
    unit.disconnect(bus);
    unit.worker();
}
int midi88(int b0, int b1, int b2, int b3) {
    uint8_t bytes[] = {uint8_t(b0), uint8_t(b1), uint8_t(b2), uint8_t(b3)};
    return mode == Mode::Solo && unit.player.packet(bytes);
}
const char* control88(const char* in) {
    reply[0] = 0;
    while (*in)
        line.feed(*in++, command);
    return reply;
}
int16_t* frame88() {
    if (mode == Mode::Solo)
        unit.player.render(audio);
    else
        memset(audio, 0, sizeof audio);
    return audio;
}
}

#ifndef __EMSCRIPTEN__
int main(int argc, char** argv) {
    assert(argc == 2);
    auto expect = [](const char* cmd, const char* result) {
        auto actual = control88(cmd);
        if (strcmp(actual, result))
            fprintf(stderr, "Input %s got %s expected %s\n", cmd, actual, result);
        assert(!strcmp(actual, result));
    };
    restart(request, false);
    assert(!mode88());
    restart({request.first, 0}, true);
    assert(!mode88());
    restart({0, request.second}, true);
    assert(!mode88());
    assert(parse("profile solo", Mode::Studio, false).action == Action::Unavailable);
    assert(parse("profile studio", Mode::Solo, false).action == Action::Unavailable);
    expect("profile\n", "R88 studio");
    expect("profile sth\n", "ERR");
    expect("profile so", "");
    detach88(0);
    expect("lo\n", "Studio");
    assert(!mode88());
    expect("profile solo\n", "OK");
    expect("profile\n", "R88 solo");
    expect("return 6*7\n", "42");
    expect("v=62; print(mm.level(v))\n", "62");
    expect("return mm.level()\n", "62");
    expect("mm.level(90); mm.note(60,100)", "");
    detach88(0);
    expect("return mm.level(),v\n", "62 nil");
    assert(unit.submit("mm.level(95)"));
    unit.worker();
    detach88(0);
    assert(!unit.collect());
    expect("return mm.level()\n", "62");
    assert(!strncmp(control88("mm.level(81); while true do end\n"), "ERR ", 4));
    expect("return mm.level()\n", "62");
    assert(!strncmp(control88("mm.level(128)\n"), "ERR ", 4));
    assert(
        !strncmp(control88("t={};for i=1,19 do t[2^i]=i end; s='X';for i=1,19 do s=s..s end\n"), "ERR ", 4));
    assert(!strncmp(control88("for i=1,17 do mm.note(60,i) end\n"), "ERR ", 4));
    expect("print(mm.status())\n", "solo level=62 rev=1 voices=0 frames=0 midi=0");
    assert(!midi88(25, 144, 60, 90) && !midi88(8, 144, 60, 90) && !midi88(9, 144, 190, 90));
    expect("mm.note(64,100)\n", "OK");
    assert(unit.player.keys.active() == 1);
    assert(midi88(9, 144, 60, 90));
    detach88(0);
    assert(unit.player.keys.active() == 1);
    detach88(1);
    assert(!unit.player.keys.active());
    expect("REBOOT\n", "R88 REBOOT");
    assert(!mode88());
    expect("profile solo\n", "OK");
    expect("!R80 BOOTSEL\n", "R88 BOOTSEL");
    expect("BOOTSEL\n", "R88 BOOTSEL");
    expect("return mm.level()\n", "96");
    auto* out = fopen(argv[1], "wb");
    assert(out);
    for (int i = 0; i < 1000; ++i) {
        if (i == 32)
            for (int k : {60, 64, 67, 71})
                assert(midi88(9, 144, k, 98));
        if (i == 160) {
            assert(midi88(11, 176, 64, 127));
            assert(unit.player.keys.active() == 4);
        }
        if (i == 240)
            for (int k : {60, 64, 67, 71})
                assert(midi88(8, 128, k, 0));
        if (i == 300)
            detach88(0);
        if (i == 360)
            assert(midi88(11, 176, 7, 82));
        if (i == 400) {
            assert(unit.player.keys.active() == 4);
            assert(midi88(11, 176, 64, 0));
        }
        if (i == 650)
            expect("mm.note(72,110)\n", "OK");
        if (i == 740)
            expect("mm.note(72,0)\n", "OK");
        assert(fwrite(frame88(), 2, 48, out) == 48);
    }
    fclose(out);
    expect("return mm.status()\n", "solo level=82 rev=1 voices=0 frames=48000 midi=11");
    printf("1 s at 48000 Hz, 4 voices, CDC detach during sustain, CC7 + Lua, peak Lua heap in phrase %zu "
           "bytes\n",
           unit.shell.peak);
    expect("profile studio\n", "OK");
    expect("profile\n", "R88 studio");
    assert(!mode88());
    expect("profile solo\n", "OK");
    expect("return mm.level()\n", "96");
    reset88();
    assert(!mode88());
    puts("Selection, bad ticket, readback, rollback of failed edits, disconnect, watchdog fallback and "
         "return passed.");
}
#endif
