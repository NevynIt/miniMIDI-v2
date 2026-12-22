#include "concert.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace r119;
static Concert band;
static Take reference, take;
constexpr const char *names[] = {"dry", "octave", "echo", "main"};
static void report(const char *label, const Take &t, unsigned gap = 0, unsigned mute = 0) {
    for (int track = 0; track < Count; track++) {
        unsigned changed = 0, first = samples, peak = 0, last = 0;
        uint64_t energy = 0;
        const auto &pcm = t.pcm[track];
        for (unsigned n = 0; n < samples; n++) {
            int v = pcm[n];
            if (v) {
                if (first == samples)
                    first = n;
                last = n;
                if (unsigned(std::abs(v)) > peak)
                    peak = std::abs(v);
            }
            energy += v * v;
            changed += v != reference.pcm[track][n];
            if (gap || mute) {
                unsigned lost = mute | ((n / 96 >= gapStart && n / 96 < gapEnd) ? gap : 0);
                int dry = reference.pcm[Dry][n];
                int b = lost & r117::B ? 0 : reference.pcm[Octave][n];
                int c = lost & r117::C ? 0 : reference.pcm[Echo][n];
                assert(v == (track == Dry ? dry : track == Octave ? b : track == Echo ? c : dry + b + c));
            }
        }
        printf("%s,%s,%08x,%u,%.3f,%d,%d,%u,%u,%u\n", label, names[track],
               mmb1::crc32(reinterpret_cast<const uint8_t *>(pcm), sizeof pcm), peak,
               std::sqrt(double(energy) / samples), first == samples ? -1 : int(first / 2),
               first == samples ? -1 : int(last / 2), changed, t.missing[0], t.missing[1]);
    }
}
static void save(const char *name, const Take &t) {
    auto f = fopen(name, "wb");
    assert(f && fwrite(&t.pcm, 1, sizeof t.pcm, f) == sizeof t.pcm && fclose(f) == 0);
}
int main() {
    puts("scenario,track,pcm16le_crc32,peak,rms,first_frame,last_frame,changed_samples,b_lost_blocks,c_lost_"
         "blocks");
    assert(reference.render(band, settings()));
    assert(reference.peakVoices == 3 && !band.b.endpoint.worker.steals);
    for (auto &row : reference.pcm)
        for (unsigned i = samples - 4800; i < samples; i++)
            assert(!row[i]);
    assert(reference.pcm[Octave][56]);
    for (unsigned n = 0; n < 56; n++)
        assert(!reference.pcm[Octave][n]);
    for (unsigned n = 0; n < samples; n++) {
        auto send = [](int i) { return i < 0 ? 0 : r117::gain(reference.pcm[Dry][i], 96); };
        int wet = send(int(n) - 12000) / 2 + send(int(n ^ 1) - 24000) / 4;
        assert(reference.pcm[Echo][n] == r117::gain(wet, 80));
    }
    fprintf(stderr,
            "hits=%u strikes=%u peak_voices=%u steals=%u clips=%u drops=%u mixHash=%08x run=1 blocks=%u\n",
            band.a.source.hits, band.b.endpoint.worker.strikes, reference.peakVoices,
            band.b.endpoint.worker.steals, band.a.clips, band.a.source.drops, band.a.mixHash, endBlock);
    for (auto &l : band.a.report)
        fprintf(stderr, "lane blocks=%u rejected=%u digest=%08x\n", l.good, l.bad, l.digest);
    report("full", reference);
    save("build-r119/full.pcm", reference);
    for (unsigned mask : {2, 4, 6}) {
        assert(take.render(band, settings(), mask));
        assert(take.missing[0] == ((mask & 2) ? 500 : 0) && take.missing[1] == ((mask & 4) ? 500 : 0));
        assert(band.a.report[1].bad == take.missing[0] && band.a.report[2].bad == take.missing[1]);
        assert(!band.b.report[1].bad && !band.c.report[2].bad);
        report(mask == 2 ? "lost_B" : mask == 4 ? "lost_C" : "lost_BC", take, mask);
        if (mask == 4)
            save("build-r119/lost-c.pcm", take);
        assert(take.render(band, settings(), 0, mask));
        report(mask == 2 ? "mute_B" : mask == 4 ? "mute_C" : "dry_only", take, 0, mask);
    }
    for (unsigned mask : {2, 4, 6}) {
        assert(take.render(band, settings(), mask, 0, true));
        assert(band.b.report[0].bad == take.missing[0] && band.c.report[0].bad == take.missing[1]);
        assert(!band.a.report[1].bad && !band.a.report[2].bad);
        constexpr int stop = gapStart * 96, resume = gapEnd * 96;
        for (int n = 0; n < int(samples); n++) {
            // Held chord is never re-created. The next fresh F4 is at 162000.
            const int doubled = (mask & 2) && n >= stop && n < 162000 * 2 ? 0 : reference.pcm[Octave][n];
            const auto sent = [&](int i) {
                if (i < 0 || (mask & 4 && n >= stop && i < resume))
                    return 0;
                return r117::gain(reference.pcm[Dry][i], 96);
            };
            const int echo = r117::gain(sent(n - 12000) / 2 + sent((n ^ 1) - 24000) / 4, 80);
            assert(take.pcm[Dry][n] == reference.pcm[Dry][n] && take.pcm[Octave][n] == doubled &&
                   take.pcm[Echo][n] == echo && take.pcm[Main][n] == reference.pcm[Dry][n] + doubled + echo);
        }
        report(mask == 2 ? "input_B" : mask == 4 ? "input_C" : "input_BC", take);
        if (mask == 6)
            save("build-r119/input-bc.pcm", take);
    }
    assert(take.render(band, settings(1)));
    assert(!std::memcmp(take.pcm, reference.pcm, 2 * sizeof(take.pcm[0])));
    assert(std::memcmp(take.pcm[Echo], reference.pcm[Echo], sizeof(take.pcm[0])));
    report("long", take);
    save("build-r119/long.pcm", take);
    assert(take.render(band, settings(0, 0, 80)));
    report("voice_zero", take, 0, 2);
    assert(take.render(band, settings(0, 64, 0)));
    report("wet_zero", take, 0, 4);
    assert(take.render(band, settings(0, 127, 127)));
    report("unity", take);
    assert(take.render(band, settings()) && !std::memcmp(reference.pcm, take.pcm, sizeof(take.pcm)));
}
