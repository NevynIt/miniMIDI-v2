// Digital event-clock replay, never opens original sample files or an audio device.
#include "palette.hpp"
#include "store.hpp"
#include <cassert>
#include <cstdio>
#include <iostream>
#include <numeric>
#include <vector>
#ifdef NDEBUG
#error "Run the experiment with assertions enabled"
#endif

using namespace palette;
static Store ext;
static Instrument p;
static uint8_t staging[PageBytes];
static std::vector<unsigned> costs[2][9];
static void loadTimes(const char *path) {
    auto f = fopen(path, "r");
    assert(f);
    char row[100], source[4];
    assert(fgets(row, sizeof(row), f) && !strncmp(row, "source,streams,request,us", 25));
    unsigned n, i, us;
    while (fscanf(f, "%3[a-z0-9],%u,%u,%u\n", source, &n, &i, &us) == 4) {
        assert((!strcmp(source, "sf2") || !strcmp(source, "wav")) &&
               (n == 0 || n == 1 || n == 2 || n == 4 || n == 8) && us);
        auto &v = costs[source[0] == 'w'][n];
        assert(v.size() == i);
        v.push_back(us);
    }
    assert(feof(f));
    fclose(f);
    for (auto &file : costs)
        for (auto streams : {0, 1, 2, 4, 8})
            assert(file[streams].size() == 1024);
}

static void generate(Request q, uint8_t *dst) {
    auto &file = p.index.files[q.file];
    assert(q.size && q.size <= PageBytes && q.offset <= file.size &&
           q.size <= file.size - q.offset);
    // Stable substitute bytes. No private PCM leaves A.
    unsigned state = (q.file + 17u) * 293u;
    for (unsigned i = 0; i < q.size; ++i)
        dst[i] = uint8_t(((q.offset + i) * 1103515245u + state) >> 24);
}

struct Run {
    const std::vector<unsigned> &times;
    unsigned extra, copyUs, split, stall;
    bool external() const { return copyUs > 0; }
    unsigned armUs = 0, disk = 0, hits = 0, pre = 0;
    unsigned cost(Request q, unsigned i) {
        // Preserve the ordered R13 timings. Allow a fifth sector for unaligned
        // pages. Charge a full 2 KiB service even for short reads.
        return times[i % times.size()] + ((q.offset % 512 + q.size) > 2048 ? 250u : 0u);
    }
    void prime(unsigned pages, unsigned rolling) {
        reset(p, pages);
        Starts s;
        ext.clear();
        bool ok = prepare(
            p, rolling, true,
            [&](Request q, uint8_t *dst) {
                armUs += cost(q, pre++);
                generate(q, dst);
                return true;
            },
            s);
        assert(ok && s.attacks == 89 && s.compact == 1);
        p.cache.setGrid(p.index, split);
        if (!external())
            return;
        // External windows use the exact same pitch-independent page grid
        // as the internal cache. Fill every attack through 200 ms plus every
        // loop, regardless of which instrument or velocity will play next.
        for (unsigned i = 0; i < p.index.head->zones; ++i) {
            auto &z = p.index.zones[i];
            auto grid = p.cache.tails[i];
            unsigned unit;
            for (unsigned k = p.cache.starts[i].limit; k < z.frames; k += unit) {
                unit = (k == p.cache.starts[i].limit ? grid.first : grid.step);
                if (k >= z.rate / 5 && !(z.loop && k < z.end && k + unit > z.begin))
                    continue;
                Request q{z.file, z.offset + k * z.stride(),
                          std::min(unit, unsigned(z.frames) - k) * z.stride()};
                if (ext.get(q))
                    continue;
                armUs += cost(q, pre++) + copyUs;
                generate(q, staging);
                assert(ext.put(q, staging, q.size, true));
            }
        }
        assert(ext.count < Store::Slots);
    }

    void pass(Piece piece, unsigned keys, unsigned blocks, unsigned round) {
        p.silence();
        p.stats = {};
        p.limit = 16;
        p.seed = 72343;
        p.serial = 0;
        for (auto &f : p.fx)
            f = studio::FxImage::ember();
        // Keep only the prepared internal attacks and any external LRU across
        // repeats. A partly read page never becomes a hit in the next pass.
        for (unsigned i = 0; i < p.cache.count; i++) {
            p.cache.pages[i].region = nullptr;
            p.cache.pages[i].stamp = 0;
        }
        p.cache.pending = nullptr;
        unsigned ready = 0, first = 0, now = 0, before = disk, hit0 = hits, elapsed = 0;
        bool miss = false;
        for (unsigned b = 0; b < blocks; ++b) {
            event(p, piece, keys, b);
            p.tick();
            if (!first && p.stats.starved)
                first = b + 1;
            unsigned boundary = (b + 1) * 4000 / 3;
            while (p.request()) {
                auto q = p.cache.request;
                if (!ready) {
                    auto data = external() ? ext.get(q) : nullptr;
                    miss = !data;
                    if (miss) {
                        generate(q, staging);
                        auto us = cost(q, disk++);
                        // Inject just one long service on the 65th live miss of
                        // this pass. It was observed outside the render phase.
                        if (disk - before == 65)
                            us = std::max(us, stall);
                        ready = now + us + extra + copyUs;
                    } else {
                        ++hits;
                        memcpy(staging, data, q.size);
                        ready = now + copyUs;
                    }
                    elapsed += ready - now;
                }
                if (ready > boundary)
                    break;
                now = ready;
                ready = 0;
                if (external() && miss)
                    assert(ext.put(q, staging, q.size));
                assert(p.cache.supply(staging, q.size));
            }
            now = boundary;
        }
        printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", round, armUs, ext.pinned, ext.count,
               disk - before, hits - hit0, p.stats.peakVoices, p.stats.steals, p.stats.starved,
               p.stats.missing, first, elapsed, p.stats.attacks);
    }
};
// Exercise every alignment for mono/stereo 16- and 24-bit sources, including
// impossible sector alignment. Check forward and random entry into every page.
static void testGrid() {
    Region z{};
    Index idx{};
    idx.zones = &z;
    auto &c = p.cache;
    c.clear(6);
    c.firstZone = &z;
    c.startCount = 1;
    c.starts[0] = {&z, 0, 211, 0, true, staging};
    z.frames = 6501;
    for (unsigned bits : {16, 24})
        for (unsigned channels : {1, 2})
            for (unsigned offset = 0; offset < 512; offset++) {
                z.bits = bits;
                z.channels = channels;
                z.offset = offset;
                for (bool split : {false, true}) {
                    c.setGrid(idx, split);
                    assert(!c.need(z, 210));
                    unsigned k = 211;
                    while (k < z.frames) {
                        assert(c.need(z, k) && c.first == k && c.frames > 0);
                        auto q = c.request;
                        assert(q.offset == offset + k * z.stride() &&
                               q.size == c.frames * z.stride());
                        assert(q.size <= PageBytes &&
                               q.offset + q.size <= offset + z.frames * z.stride());
                        if (split && k > 211 && offset % std::gcd(512u, z.stride()) == 0)
                            assert(q.offset % 512 == 0);
                        unsigned end = k + c.frames;
                        c.pending = nullptr;
                        assert(c.need(z, end - 1) && c.first == k && c.frames == end - k);
                        c.pending = nullptr;
                        k = end;
                    }
                    assert(k == z.frames && !c.need(z, z.frames));
                }
            }
    c.clear();
}

static void testCache() {
    ext.clear();
    auto q = [](unsigned i) { return Request{1, i * PageBytes, PageBytes}; };
    assert(!ext.put(q(0), staging, 1, true));
    for (unsigned i = 0; i < Store::Slots; i++) {
        staging[1] = i;
        assert(ext.put(q(i), staging, PageBytes, i < 10));
    }
    assert(ext.get(q(10))[1] == 10);
    assert(ext.put(q(Store::Slots), staging, PageBytes));
    assert(!ext.get(q(11)) && ext.get(q(10)) && ext.get(q(0)));
    assert(!ext.get({0, 0, PageBytes}) && !ext.get({1, 0, 1}));
    ext.clear();
    assert(!ext.get(q(0)));
    fprintf(stderr, "cache bytes=%zu player bytes=%zu\n", sizeof(ext), sizeof(p));
}

int main(int argc, char **argv) {
    testGrid();
    testCache();
    if (argc == 1)
        return 0;
    assert(argc == 2);
    loadTimes(argv[1]);
    std::vector<uint8_t> in{std::istreambuf_iterator<char>(std::cin), {}};
    assert(p.load(in.data(), in.size()) && p.index.head->zones == 127 &&
           p.index.head->programs == 11);
    struct Score {
        const char *name;
        Piece piece;
        unsigned keys, blocks, n;
        bool wavSeek = false;
    };
    Score scores[] = {{"kit", Drums, 1, 1000, 8},
                      {"capped", CappedKit, 1, 1000, 8},
                      {"organ", Organ, 1, 1500, 1},
                      {"layers", Layers, 1, 4500, 1},
                      {"layers", Layers, 4, 6000, 4},
                      {"stereo", palette::Stereo, 1, 3000, 2},
                      {"stereo", palette::Stereo, 2, 3000, 4},
                      {"stereo", palette::Stereo, 3, 3000, 8},
                      {"stereo", palette::Stereo, 4, 3000, 8},
                      {"stereo", palette::Stereo, 6, 3000, 8},
                      {"stereo", palette::Stereo, 8, 3000, 8},
                      {"octave", Octave, 1, 1500, 2},
                      {"octave", Octave, 2, 1500, 4},
                      {"octave", Octave, 4, 1500, 8},
                      {"change", Change, 1, 2100, 0},
                      {"change", Change, 1, 2100, 0, true},
                      {"loose", Loose, 1, 3000, 1},
                      {"loose", Loose, 2, 3000, 2},
                      {"loose", Loose, 3, 3000, 4},
                      {"loose", Loose, 4, 3000, 4},
                      {"loose", Loose, 6, 3000, 8},
                      {"overlap", Overlap, 3, 3000, 8}};
    puts("piece,keys,blocks,source,streams,pages,rolling,split,copy_us,extra_us,stall_us,pass,arm_"
         "us,pinned,"
         "ext_"
         "used,sd,hits,peak,steals,gaps,missing,first_block,busy_us,attacks");
    for (auto &score : scores) {
        unsigned wav = score.piece == Loose || score.wavSeek;
        struct Stress {
            unsigned extra, stall;
        };
        for (auto stress : {Stress{0, 0}, Stress{250, 0}, Stress{600, 0}, Stress{250, 30447}}) {
            auto [extra, stall] = stress;
            struct Profile {
                unsigned pages, rolling, copy, split;
            };
            for (auto profile :
                 {Profile{56, 13, 0, 0}, Profile{56, 13, 0, 1}, Profile{56, 17, 0, 1},
                  Profile{112, 48, 0, 1}, Profile{112, 48, 60, 1}, Profile{112, 48, 250, 1}}) {
                auto [pages, rolling, copy, split] = profile;
                Run r{costs[wav][score.n], extra, copy, split, stall};
                r.prime(pages, rolling);
                for (unsigned pass : {1, 2}) {
                    printf("%s,%u,%u,%s,%u,%u,%u,%u,%u,%u,%u,", score.name, score.keys,
                           score.blocks, wav ? "wav" : "sf2", score.n, pages, rolling, split, copy,
                           extra, stall);
                    r.pass(score.piece, score.keys, score.blocks, pass);
                }
            }
        }
    }
}
