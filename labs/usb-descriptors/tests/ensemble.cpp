// Exercise the same Fixed16 rack, step editor, MIDI insert and wiring off the bench.
#include "band.hpp"
#include "duet.hpp"
#include "transfer.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
std::vector<engine::Midi> sent[5];
void expect(bool pass) {
    assert(pass);
}
void command(const char* line) {
    bool ok = false;
    expect(band::command(line, ok) && ok);
}
uint32_t fields[15], routes[10];
unsigned rows() {
    band::status(fields, routes);
    expect(!fields[12] && !fields[13]);
    return fields[5];
}
void edit(const char* line, const char* result) {
    char reply[1024]{};
    expect(band::scoreEdit(line, reply, sizeof reply));
    expect(!strcmp(reply, result));
}
} // namespace
namespace duet {
UsbWindow::UsbWindow() : owner(false) {}
UsbWindow::~UsbWindow() = default;
} // namespace duet
namespace band {
void output(unsigned dest, engine::Midi m) {
    expect(dest < 5);
    sent[dest].push_back(m);
}
void release() {
    for (auto& log : sent)
        log.clear();
}
} // namespace band
int main() {
    band::Transfer t;
    expect(!t.begin(0, 12) && !t.begin(1, 2049) && t.begin(2, 12));
    expect(!t.append("1 0f") && !t.append("0 a") && !t.append("0 33xz") && !t.size);
    expect(t.append("0 f0a0") && t.bytes[1] == 160 && !t.append("0 00") &&
           !t.append("2 0000000000000000000000"));
    expect(engine::init());
    engine::reset();
    engine::Frame in[64]{}, out[64]{};
    in[0] = {{8000, -4000}};
    expect(engine::process(in, out, {}));
    expect(out[0].sample[0] == 8000 && out[0].sample[1] == -4000);
    command("audio 0 2");
    command("audio 1 1");
    expect(engine::process(in, out, {}));
    expect(out[0].sample[0] == -4000 && out[0].sample[1] == 8000);
    command("audio 0 1");
    command("audio 1 2");
    const uint8_t insert[] = {
#include "HARMONY.DSP.inc"
    };
    expect(!band::load(insert, sizeof insert, 1) && !band::load(insert, sizeof insert - 1, 3));
    expect(!band::image(2) && band::load(insert, sizeof insert, 3) && band::image(2));
    command("harmony 1");
    band::input({1, 9, 144, 60, 99});
    auto& notes = sent[1];
    expect(notes.size() == 3 && sent[3].size() == 3 && !sent[0].size());
    expect(engine::process(in, out, notes));
    expect(((duet::panel() >> 12) & 15) == 3);
    std::vector<unsigned> keys;
    for (auto m : notes)
        keys.push_back(m.data1);
    std::sort(keys.begin(), keys.end());
    expect(keys == std::vector<unsigned>({62, 66, 69}));
    command("minor 127");
    expect(notes.size() == 5 && notes[3].data1 == 66 && notes[4].data1 == 65);
    band::input({1, 8, 128, 60, 0});
    expect(notes.size() == 8);
    command("normal");
    command("wire 1 17");
    band::input({2, 9, 144, 61, 99});
    expect(sent[0].size() == 1 && sent[4].size() == 1 && sent[1].empty());
    command("normal");
    for (int song = 0; song <= 5; song++) {
        char line[16];
        std::snprintf(line, sizeof line, "song %d", song);
        command(line);
        unsigned count = rows();
        std::printf("Song %d, %u rows\n", song, count);
        expect((song == 0) == (count == 0));
        if (song == 1) {
            edit("score flip 1 0 3", "OK");
            expect(rows() == count + 1);
            edit("score flip 1 1 3", "ERR");
            edit("score flip 1 0 3", "OK");
            expect(rows() == count);
        }
        command("start");
        for (unsigned ms = 0; ms < 4000; ms++)
            band::advance();
        rows();
        expect(fields[1] && (!song || fields[11] > 0));
        command("halt");
    }
}
