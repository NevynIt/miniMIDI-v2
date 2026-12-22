// Fixed Wasm functions render the same graphs as Alpha. Arm module bytes are
// verified, relocated and cached as data only, never executable in the browser.
#include "reader.hpp"
#include "concert.hpp"
#include <new>
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
namespace r35 {
alignas(1024) uint8_t arena[Pages * Page];
}
using namespace atlas;
extern "C" bool atlas_mount(const uint8_t *, unsigned);
namespace {
struct Demo : Reader {
    bool corrupt = false;
    bool fetch(const char *name, void *dest, unsigned n) {
        if (!Reader::fetch(name, dest, n))
            return false;
        if (corrupt && name[0] == 'M')
            static_cast<uint8_t *>(dest)[0] ^= 1;
        return true;
    }
} media;
struct View {
    uint16_t current, used, voices, previous, loads, hits, evicted, swaps, last;
    uint16_t page[64];
    void update(const Player &p) {
        auto &b = p.bank;
        current = b.program(b.current);
        loads = b.loads;
        hits = b.hits;
        evicted = b.evictions;
        swaps = b.swaps;
        last = b.lastEvicted;
        used = voices = previous = 0;
        for (auto &cell : page)
            cell = None;
        for (unsigned i = 0; i < 64; i++) {
            auto slot = b.slots[i];
            if (slot.object != None) {
                ++used;
                voices += slot.voices;
                if (i != b.current)
                    previous += slot.voices;
                page[b.layout.run[i].start] = slot.object + (slot.voices << 8);
            }
        }
    }
};
static_assert(sizeof(View) == 146);
alignas(4) uint8_t image[volumeBytes];
Concert c;
View trace[Blocks], now;
int16_t take[Frames * Blocks], chunk[Frames * 20], waves[Programs][384];
unsigned preview = 0;
bool valid = false;
} // namespace
API uint8_t *volume() { return image; }
API unsigned boot() {
    valid = false;
    if (!same(image, volumeBytes, volumeHash) || !atlas_mount(image, volumeBytes))
        return 0;
    new (&c) Concert{};
    new (&media) Demo{};
    if (c.start(media) != Status::Ok || !c.player.bank.commit(0))
        return 0;
    // The plots use a fresh, identically voiced D4. Compare the entire array
    // with the independent flash diagnostic's 128-attack checksum.
    for (unsigned id = 0; id < Programs; id++) {
        Word35 op[11]{};
        op[8] = steps[62];
        op[9] = 96;
        op[10] = 48;
        unsigned level = 0;
        for (unsigned k = 0; k < 8; k++) {
            int32_t sum[48]{};
            Block35 b{op, &level, sum, 1, nullptr, nullptr};
            fixed(id, &b);
            for (unsigned i = 0; i < 48; i++)
                waves[id][k * 48 + i] = sum[i];
        }
    }
    preview = 0;
    valid = true;
    return 1;
}
API int16_t *plots() { return &waves[0][0]; }
API const char *title(unsigned id) {
    auto &s = c.player.bank.stage;
    return valid && id < Programs && s.inspect(media, id + 2) == Status::Ok ? s.row.name : nullptr;
}
API int16_t *concert() {
    if (!valid)
        return nullptr;
    new (&c) Concert{};
    preview = 0;
    if (c.start(media) != Status::Ok)
        return nullptr;
    for (unsigned k = 0; k < Blocks; k++) {
        if (c.prepare(media, k) != Status::Ok)
            return nullptr;
        c.audio(k);
        std::memcpy(take + k * Frames, c.pcm, sizeof c.pcm);
        trace[k] = {};
        trace[k].update(c.player);
    }
    return take;
}
API const View *view(unsigned k) {
    if (k < Blocks)
        return trace + k;
    now = {};
    now.update(c.player);
    return &now;
}
API unsigned choose(unsigned id, bool broken) {
    if (!valid || id >= Programs)
        return unsigned(Status::Format);
    auto &b = c.player.bank;
    if (broken && b.find(id + 2) != None)
        return unsigned(Status::Busy);
    auto rc = b.request(id, 0);
    media.corrupt = broken;
    while (rc == Status::Ok && !b.ready)
        rc = b.service(media);
    media.corrupt = false;
    if (rc == Status::Ok && !b.commit(0))
        return unsigned(Status::Busy);
    return unsigned(rc);
}
API unsigned key(unsigned pitch, unsigned velocity) { return valid && c.player.note(pitch, velocity); }
API void answer() {
    if (preview)
        key(81, 0);
    preview = key(81, 94) ? 270 : 0;
}
API const int16_t *pump() {
    for (unsigned k = 0; k < 20; k++) {
        int32_t sum[Frames]{};
        if (preview && !--preview)
            key(81, 0);
        c.player.render(sum, Frames);
        c.player.retire();
        for (unsigned i = 0; i < Frames; i++)
            chunk[k * Frames + i] = int16_t(sum[i]);
    }
    return chunk;
}
API void silence() {
    c.player.panic();
    preview = 0;
    // The web controller requires a new gesture to start another voice.
    c.player.bank.muted = false;
}
