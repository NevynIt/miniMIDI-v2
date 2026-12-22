#include "reader.hpp"
#include "file.hpp"
#include "concert.hpp"
#include <algorithm>
#include <chrono>
#include <set>
#include <vector>
#include <string>
namespace r35 {
alignas(1024) uint8_t arena[Pages * Page];
}
using namespace atlas;
using Clock = std::chrono::steady_clock;
double us(Clock::time_point start) {
    return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}

struct Media : Reader {
    Status fault = Status::Ok;
    bool index(unsigned id, Row &row) {
        if (!Reader::index(id, row))
            return false;
        if (fault == Status::Target)
            row.target ^= 1;
        if (fault == Status::Abi)
            row.abi ^= 1;
        if (fault == Status::Format)
            row.needs = 0;
        return true;
    }
    bool fetch(const char *name, void *dest, unsigned n) {
        if (fault == Status::Missing && !strcmp(name, "Modules/M001.ARM"))
            return false;
        if (!Reader::fetch(name, dest, n))
            return false;
        if (fault == Status::Integrity)
            static_cast<char *>(dest)[n / 2] ^= 1;
        return true;
    }
};
// No bank, switching or loader. One independent fixed part per note-on,
// with the intended instrument written directly into the score.
std::vector<int32_t> reference() {
    std::vector<int32_t> mixed(Blocks * Frames);
    for (auto e : score)
        if (e.vel) {
            auto release = std::find_if(score, score + count, [&](Event off) {
                return off.key == e.key && !off.vel && off.frame > e.frame;
            });
            assert(release != score + count);
            unsigned id = (e.frame == 108000 || e.frame == 126000) ? 127 : e.frame == 162000 ? 56 : 0;
            unsigned level = 0;
            Word35 op[11]{};
            op[8] = steps[e.key];
            op[9] = e.vel;
            for (unsigned t = e.frame; t < release->frame || level;) {
                bool held = t < release->frame;
                auto n = std::min(held ? release->frame - t : Blocks * Frames - t,
                                  37u); // independent segmentation
                assert(n);
                op[10] = n;
                Block35 b{op, &level, mixed.data() + t, held, nullptr, nullptr};
                assert(fixed(id, &b) == n);
                t += n;
            }
        }
    return mixed;
}
void replay(Media &media) {
    auto ref = reference();
    auto *out = fopen("concert.pcm", "wb");
    auto *trace = fopen("trace.csv", "w");
    assert(out && trace);
    fprintf(
        trace,
        "tick,program,page,active_voices,old_voices,release_voices,swaps,loads,hits,evicted,last_evicted\n");
    Concert c;
    auto &p = c.player;
    auto &b = p.bank;
    auto t = Clock::now();
    assert(c.start(media) == Status::Ok);
    double cold = us(t);
    assert(b.loads == 3 && b.links == 2 && b.current == None);
    unsigned misses = 0, totalMiss = 0;
    double setupMax = 0, audioMax = 0, bothMax = 0, warm = 0, back = 0;
    for (unsigned k = 0; k < Blocks; k++) {
        auto start = Clock::now();
        auto reads = media.reads;
        if (k == 3460)
            assert(b.find(2) == None);
        assert(c.prepare(media, k) == Status::Ok);
        auto setup = us(start);
        if (k == 2950) {
            assert(b.hits && media.reads == reads);
            warm = setup;
        }
        if (k == 3460) {
            assert(media.reads == reads + 2);
            back = setup;
        }
        auto before = media.reads;
        t = Clock::now();
        c.audio(k);
        auto audio = us(t), both = us(start);
        assert(before == media.reads);
        setupMax = std::max(setupMax, setup);
        audioMax = std::max(audioMax, audio);
        bothMax = std::max(bothMax, both);
        misses += audio > 1000;
        totalMiss += both > 1000;
        unsigned nv = 0, old = 0, release = 0;
        for (auto &w : p.v)
            if (w.live) {
                nv++;
                old += w.slot != b.current;
                release += !w.down;
                if (k >= 2000 && k <= 3251 && (w.key == 62 || w.key == 65 || w.key == 69))
                    assert(b.program(w.slot) == 0);
            }
        if (k == 2250)
            assert(nv == 4 && old == 3 && b.program(b.current) == 127);
        if (k == 3125)
            assert(release == 3 && old == 4 && b.program(b.current) == 127);
        if (k == 3500)
            assert(nv == 2 && old == 1 && b.program(b.current) == 0);
        for (unsigned j = 0; j < Frames; ++j)
            assert(c.pcm[j] == ref[k * Frames + j]);
        assert(fwrite(c.pcm, 2, Frames, out) == Frames);
        if (k % 25 == 0 || change(k).id != None || k == 3110)
            fprintf(trace, "%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", k, b.program(b.current),
                    b.layout.run[b.current].start, nv, old, release, b.swaps, b.loads, b.hits, b.evictions,
                    b.lastEvicted);
    }
    assert(!p.drops && !c.gaps && !c.clips && !writes && c.cursor == count);
    assert(!fclose(out) && !fclose(trace));
    printf("R99 pitched strips 240000/240000 exact, PCM FNV16=%08x peak=%u voices=%u gaps=%u clips=%u "
           "drops=%u\n",
           c.hash, c.peak, p.peak, c.gaps, c.clips, p.drops);
    printf("publishes=%u loads=%u hits=%u links=%u evictions=%u final=%u reads=%u bytes=%u writes=%u\n",
           b.swaps, b.loads, b.hits, b.links, b.evictions, b.program(b.current), media.reads, media.bytes,
           writes);
    printf("Host us first prepare %.3f warm %.3f revisit %.3f max setup %.3f render %.3f total %.3f misses "
           "render %u/5000 combined %u/5000\n",
           cold, warm, back, setupMax, audioMax, bothMax, misses, totalMiss);
}
void faults(Media &m) {
    Player p;
    auto &b = p.bank;
    auto load = [&](unsigned id) {
        auto rc = b.request(id, 0);
        while (rc == Status::Ok && !b.ready)
            rc = b.service(m);
        if (rc == Status::Ok)
            assert(b.commit(0));
        return rc;
    };
    auto play = [&] {
        int32_t sum[48]{};
        p.render(sum, 48);
        return std::any_of(sum, sum + 48, [](int32_t x) { return x != 0; });
    };
    assert(b.stage.open(m) == Status::Ok && p.note(60, 82));
    m.fault = Status::Missing;
    assert(load(0) == Status::Missing && b.current == None && !b.pending() && play());
    m.fault = Status::Ok;
    assert(b.request(4, 0) == Status::Ok && b.service(m) == Status::Ok);
    assert(!b.ready && b.cancel() == Status::Cancelled && !b.commit(1) && play());
    assert(load(0) == Status::Ok && p.note(60, 0) && p.note(67, 100));
    auto owner = b.current;
    for (auto fault : {Status::Integrity, Status::Target, Status::Abi, Status::Format}) {
        m.fault = fault;
        assert(load(1) == (fault == Status::Format ? Status::Integrity : fault));
        assert(!b.pending() && b.current == owner && play());
    }
    m.fault = Status::Ok;
    m.detach();
    assert(load(1) == Status::Missing && play() && b.current == owner && b.stage.open(m) == Status::Ok);
    // 60 pages reserved for other R35 clients, two shared, two instruments.
    assert(b.layout.place(63, 60) == r35::Ok && load(127) == Status::Ok && p.note(72, 90));
    assert(load(4) == Status::NoRoom && play());
    assert(p.note(67, 0) && load(4) == Status::NoRoom && b.program(b.current) == 127);
    for (int k = 0; k < 129; k++) {
        assert(play());
        p.retire();
    }
    assert(load(4) == Status::Ok && b.find(2) == None && b.evictions == 1);
    assert(b.request(127, 10) == Status::Ok && b.cancel() == Status::Cancelled && !b.commit(10));
    assert(b.request(4, 0) == Status::Ok);
    p.panic();
    assert(!play() && !p.note(70, 80) && !b.pending() && !b.commit(10) && b.request(4, 0) == Status::Muted);
    for (auto &slot : b.slots)
        assert(!slot.voices);
    b.muted = false;
    assert(p.note(62, 90) && play());
    b.rendering = true;
    assert(b.request(2, 0) == Status::Busy && b.service(m) == Status::Busy);
    puts("Dependency, cancelled stage + hit, altered code + row, wrong target + ABI, detach, pinned full, "
         "retry, Panic, audio guard passed");
}
void slow(Media &m) {
    Concert c;
    auto &p = c.player;
    auto &b = p.bank;
    assert(c.start(m) == Status::Ok && b.commit(0) && p.note(62, 88));
    assert(b.request(127, 10) == Status::Ok);
    // Postpone completion, not the audio clock. No wall-clock sleep.
    for (unsigned k = 0; k < 151; k++) {
        if (k == 75)
            assert(b.service(m) == Status::Ok);
        assert(b.commit(k) == (k == 75));
        if (k == 10 || k == 75)
            assert(p.note(k == 10 ? 65 : 69, 90));
        int32_t sum[48]{};
        p.render(sum, 48);
        assert(std::any_of(sum, sum + 48, [](int32_t x) { return x != 0; }));
    }
    assert(b.program(p.v[1].slot) == 0 && b.program(p.v[2].slot) == 127);
    puts("Modelled 75ms delayed completion, due 10ms, switched 75ms, 151/151 blocks audible in PCM");
}
void catalogue(Media &m) {
    Player p;
    auto &b = p.bank;
    assert(b.stage.open(m) == Status::Ok);
    std::set<unsigned> heard;
    auto f = fopen("catalogue.pcm", "wb");
    assert(f);
    for (unsigned id = 0; id < Programs; ++id) {
        assert(b.request(id, 0) == Status::Ok);
        while (!b.ready)
            assert(b.service(m) == Status::Ok);
        assert(b.commit(0) && p.note(62, 96));
        unsigned h = 2166136261;
        for (unsigned i = 0; i < 8; i++) {
            int32_t sum[48]{};
            p.render(sum, 48);
            for (auto x : sum) {
                h = (h ^ uint16_t(x)) * 16777619;
                int16_t y = x;
                assert(fwrite(&y, 2, 1, f) == 1);
            }
        }
        heard.insert(h);
        p.panic();
        b.muted = false;
    }
    assert(!fclose(f) && heard.size() == Programs && b.evictions == 66);
    printf("%zu/128 different D4 attacks. Stage %zu B, bank %zu B, player %zu B, concert %zu B, FATFS %zu B, "
           "FIL %zu B\n",
           heard.size(), sizeof(Stage), sizeof b, sizeof p, sizeof(Concert), sizeof(FATFS), sizeof(FIL));
}
void asynchronous();
void costs();
int main() {
    auto file = disposable("ATLAS.FAT");
    Media m;
    replay(m);
    faults(m);
    slow(m);
    catalogue(m);
    asynchronous();
    costs();
    assert(!writes);
    mountDisk(false, false);
    assert(!fclose(file));
}
