// Port of the Studio device loop to a single browser worker. Only the I/O,
// clock and storage medium change. Keep control, DSP and projects in C++.
#include "audio.hpp"
#include "held.hpp"
#include "projects.hpp"
#include "station.hpp"
#include "status.hpp"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif

namespace {
mm::Library files(2048);
mm::Station station(files);
mm::Ring<engine::Midi, 128> notes;
band::Transfer staging;
band::Held editor, midiKeys;
alignas(4) uint8_t workspace[studio::projects::capacity + 256];
engine::Frame input[engine::frames], output[engine::frames];
uint64_t elapsed;
unsigned phase, blocks, events, drops, faults;
std::string status;

#ifdef __EMSCRIPTEN__
EM_JS(void, terminal, (const char* text), { postMessage({log : UTF8ToString(text)}); });
EM_JS(void, midiOut, (int cable, int status, int a, int b), {
    postMessage({midi : [ cable, status, a, b ]});
});

#else
void terminal(const char* line) {
    fputs(line, stderr);
}
void midiOut(int, int, int, int) {}
#endif

void flush() {
    for (unsigned port : {0, 1})
        if (!station.ports[port].output.empty())
            terminal(station.take(port).c_str());
}
const char* describe() {
    status.assign(1, '{');
    auto fields = [](const char* name, std::span<const uint32_t> values, bool array) {
        if (status.size() > 1)
            status += ',';
        status += '"';
        status += name;
        status += "\":";
        if (array)
            status += '[';
        bool comma = false;
        for (auto v : values) {
            if (comma)
                status += ',';
            status += std::to_string(v);
            comma = true;
        }
        if (array)
            status += ']';
    };
    auto field = [&](const char* name, std::initializer_list<uint32_t> values) {
        fields(name, values, values.size() > 1);
    };
    studio::describe(fields, field, true, true);
    studio::instruments(field, 0);
    field("engine", {1, 1, events, faults});
    field("blocks", {blocks});
    field("drops", {drops});
    field("channels", {2});
    field("streams", {0});
    status += '}';
    return status.c_str();
}
} // namespace

namespace duet {
UsbWindow::UsbWindow() : owner(false) {}
UsbWindow::~UsbWindow() = default;
void send(int port, int status, int a, int b) {
    if (!port && status == 176) {
        band::release();
        return;
    }
    editor.input({uint8_t(port ? port : 1), uint8_t(status >> 4), uint8_t(status), uint8_t(a), uint8_t(b)});
}
void close() {
    for (unsigned i = 1; i < mm::nslots; ++i)
        station.stop(i);
    station.disconnect(0);
}
uint32_t luaBytes() {
    return station.synth.memory.lua;
}
} // namespace duet

namespace studio {
void arm() {}
bool pauseEngine(bool paused) {
    if (!paused) {
        notes.discard();
        engine::reset();
    }
    return true;
}
bool runBig(bool (*action)()) {
    return action();
}
bool scripted() {
    return station.running(1);
}
bool script(const char* code) {
    station.disconnect(1);
    return !code || !*code || station.exec(1, code, mm::Mode::Run, "studio");
}
} // namespace studio

void band::release() {
    editor = {};
    midiKeys = {};
    notes.discard();
    const engine::Midi panic{4, 0, 0, 0, 0};
    notes.push(&panic, 1);
    midiOut(0, 0, 0, 0);
}
void band::output(unsigned dest, engine::Midi m) {
    if (dest >= 3)
        midiOut(dest - 2, m.status, m.data1, m.data2);
    else if (!notes.push(&m, 1)) {
        ++drops;
        release();
    }
}

extern "C" {
EMSCRIPTEN_KEEPALIVE uint8_t* storage() {
    using namespace studio::projects;
    memset(flash, 255, sizeof flash);
    return flash[0];
}
EMSCRIPTEN_KEEPALIVE const studio::projects::Header* saved() {
    using namespace studio::projects;
    return stored ? bank(newest) : nullptr;
}
EMSCRIPTEN_KEEPALIVE bool start() {
    station.synth.notify = duet::send;
    station.synth.memory.capacity = 64 * 1024;
    station.synth.memory.stack = 24 * 1024;
    station.limits.slice = 96;
    station.limits.perState = 36 * 1024;
    studio::workspace(workspace);
    if (!engine::init())
        return false;
    engine::reset();
    return studio::boot();
}
EMSCRIPTEN_KEEPALIVE const char* command(const char* s, bool raw) {
    static char reply[1024];
    if (raw) {
        station.line(0, s);
        flush();
        return "OK";
    }
    if (!strcmp(s, "status"))
        return describe();
    strcpy(reply, "ERR");
    if (studio::manage(s, reply, sizeof reply, staging, false))
        return reply;
    if (!strncmp(s, "score ", 6))
        return band::scoreEdit(s, reply, sizeof reply) ? reply : "ERR";
    unsigned args[2]{};
    if (!strcmp(s, "quiet")) {
        duet::close();
        band::stop();
        notes.discard();
        engine::reset();
    } else if (!strcmp(s, "clear")) {
        blocks = drops = events = faults = 0;
    } else if (mm::match(s, "encoder", args, 2) && args[0] >= 48 && args[0] <= 55 && args[1] < 128) {
        duet::send(1, 190, args[0], args[1]);
    } else if (mm::match(s, "fx", args, 2) && args[0] <= 3 && args[1] < 128) {
        duet::fx(args[0], args[1]);
    } else if (!studio::control(s))
        return "ERR";
    return "OK";
}
EMSCRIPTEN_KEEPALIVE void detach() {
    staging.slot = 0;
    studio::cancel();
    station.disconnect(0);
    editor.release(true);
    midiKeys.release(true);
}
EMSCRIPTEN_KEEPALIVE void midi(int cable, int status, int a, int b) {
    midiKeys.input({uint8_t(cable), uint8_t(status >> 4), uint8_t(status), uint8_t(a), uint8_t(b)});
}
EMSCRIPTEN_KEEPALIVE engine::Frame* playback() {
    return input;
}
EMSCRIPTEN_KEEPALIVE const engine::Frame* render() {
    // Advance the transport and Lua against the audio clock, not a JS timer.
    phase += engine::frames;
    while (phase >= engine::rate / 1000) {
        phase -= engine::rate / 1000;
        ++elapsed;
        if (!studio::locked()) {
            if (station.openMask) {
                station.step(elapsed);
                flush();
            } else
                station.now = elapsed;
        }
        band::advance(1);
    }
    // Same per-block cap on simultaneous attacks as firmware/device.cpp.
    engine::Midi batch[6];
    unsigned count = 0, attacks = 0;
    while (count < 6 && notes.pop(batch + count, 1)) {
        auto m = batch[count++];
        if (studio::fullBatch(m, count, attacks))
            break;
    }
    events += count;
    ++blocks;
    if (!engine::process(input, output, {batch, count})) {
        ++faults;
        memset(output, 0, sizeof output);
    }
    return output;
}
}
