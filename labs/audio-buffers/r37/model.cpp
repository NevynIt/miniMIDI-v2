#include "lane.hpp"
#include <cassert>
#include <cstdio>
using namespace lane37;

static void badGrants() {
    Allocation a;
    Wire w{};
    const unsigned k = maps[1].start - Notice;
    advertise(w, k, maps[0]);
    auto damaged = w;
    damaged.set(9, 0, w.get(9, 0) ^ 1);
    assert(a.receive(k, damaged) == BadSystem);
    assert(!a.at(k + Notice)); // lease expires even if the renewal is missing
    auto forged = w;
    forged.set(10, 0, w.get(10, 0) | 3);
    forged.set(31, 0, managementCheck(forged));
    assert(a.receive(k, forged) == Rejected);
    auto late = w;
    late.set(1, 0, k + Notice - 1);
    late.set(31, 0, managementCheck(late));
    assert(a.receive(k + Notice - 1, late) == Rejected);
    assert(a.receive(k, w) == Accepted && a.receive(k, w) == Rejected);
    assert(a.at(1023)->epoch == 1 && a.at(1024)->epoch == 2);
    // A non-owner sending even the right value must be observable.
    Wire x[3]{}, logical, out;
    static Node nodes[3];
    for (unsigned i = 0; i < 3; i++) {
        nodes[i].id = i;
        nodes[i].prepare(0, nullptr, x[i]);
    }
    const Wire *in[] = {x, x + 1, x + 2};
    Record r{};
    x[B].set(0, 0, x[A].get(0, 0));
    x[A].set(5, 7, x[A].get(5, 7) ^ 1);
    nodes[0].step(0, in, logical, out, r);
    assert((r.flags & (BadData | Outside)) == (BadData | Outside));
    Node &c = nodes[C];
    c.schedule.active = maps[1];
    advertise(w, Stale, maps[1]);
    assert(c.schedule.receive(Stale, w) == Rejected);
    assert(c.prepare(Return, &logical, out) == Expired);
    Wire blank{};
    assert(!std::memcmp(&blank, &out, sizeof out));
}

static Node peers[3];
static Wire wires[3][Ring];
static Wire lane[Slots];
static Record logbook[Slots];

extern "C" const Wire *rehearse() {
    for (unsigned i = 0; i < 3; i++) {
        peers[i] = Node{};
        peers[i].id = i;
        for (unsigned k = 0; k < Hop; k++)
            assert(!peers[i].prepare(k, nullptr, wires[i][k]));
    }
    for (unsigned k = 0; k < Slots; k++) {
        const Wire *src[] = {&wires[A][k % Ring], &wires[B][k % Ring], &wires[C][k % Ring]};
        auto &m = *std::find_if(std::begin(maps), std::end(maps), [&](Map x) { return k < x.end; });
        for (unsigned i = 0; i < 3; i++) {
            Wire received;
            Record r{};
            peers[i].step(k, src, received, wires[i][(k + Hop) % Ring], r);
            assert(!(r.flags & 0xfe00));
            assert((r.flags & 15) == m.epoch && ((r.flags >> 4) & 7) == (absent(k) ? 3u : 7u));
            assert(bool(r.flags & Accepted) == (m.end < Slots && k + Notice == m.end));
            assert(bool(r.flags & Rejected) == (k == Stale));
            if (!i) {
                lane[k] = received;
                logbook[k] = r;
            } else {
                assert(!std::memcmp(&lane[k], &received, sizeof received));
                assert(!std::memcmp(&logbook[k], &r, sizeof r));
            }
        }
        for (unsigned c = 0; c < Channels; c++)
            for (unsigned f = 0; f < Frames; f++)
                for (unsigned i = 0; i < 3; i++)
                    assert(src[i]->get(f, c) == (i == m.owner(c) ? lane[k].get(f, c) : 0));
    }
    for (auto &n : peers)
        assert(n.grants == 7 && n.missing == 232 && n.stale == 1 && n.rejoined);
    assert(peers[B].played == 48 && peers[B].events == 175);
    return lane;
}
#ifndef __EMSCRIPTEN__
int main() {
    badGrants();
    rehearse();
    FILE *s = fopen("clean.raw", "rb"), *t = fopen("source.bin", "rb");
    assert(s && t);
    for (unsigned k = 0; k < Slots; k++) {
        Wire a, b;
        int16_t clean[Frames][4];
        assert(fread(&a, sizeof a, 1, t) == 1 && fread(&b, sizeof b, 1, t) == 1 &&
               fread(clean, sizeof clean, 1, s) == 1);
        assert(a.valid(A, k, DefaultLead) && b.valid(B, k, DefaultLead));
        const auto &w = lane[k];
        Batch r;
        assert(w.decode(k, r));
        const auto score = mm::schedule(k);
        assert(r.count == score.count && !std::memcmp(r.messages, score.messages, sizeof r.messages));
        for (unsigned f = 0; f < Frames; f++) {
            int wet = absent(k) ? 0 : (k >= Return && k < Return + Delay ? clean[f][1] : clean[f][2]);
            assert(int16_t(w.get(f, 2)) == clean[f][0] && int16_t(w.get(f, 3)) == wet);
            assert(w.get(f, 4) == a.get(f, 1) && w.get(f, 5) == b.get(f, 1));
            const unsigned ctrl[] = {23, 24, 25, 29};
            assert(w.get(f, 6) == (f < 4 ? a.get(ctrl[f], 0) : 0));
        }
    }
    fclose(s);
    fclose(t);
    for (auto item : {std::pair{"ref.bin", std::pair{(void *)lane, sizeof lane}},
                      std::pair{"ref.log", std::pair{(void *)logbook, sizeof logbook}}}) {
        auto *fp = fopen(item.first, "wb");
        assert(fp && fwrite(item.second.first, 1, item.second.second, fp) == item.second.second &&
               !fclose(fp));
    }
    puts("A/B/C reference matched R02 dry, R23 return and R29 MIDI + audio + controls. Fault checks passed.");
}
#endif
