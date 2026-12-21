#include "fixtures.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <bit>
using namespace replay;
using enum Kind;
namespace {
uint32_t attach(Hub& h, unsigned i, unsigned id) {
    uint32_t epoch = 0;
    auto& f = fixtures[id];
    assert(h.attach(sockets[i], i + 1, f.vid, f.pid, f.config, f.clock, epoch) == Result::Ok);
    assert(epoch && h.find(epoch));
    return epoch;
}
uint32_t open(Hub& h, uint32_t epoch, unsigned j) {
    uint32_t id = 0;
    assert(h.open(epoch, j, id) == Result::Ok && id);
    assert(h.active(epoch, j)->lease == id);
    return id;
}
void invariant(const Hub& h) {
    auto u = h.usage();
    assert(u.reserved == std::popcount(h.used) * pageBytes);
    uint32_t mask = 0;
    for (auto& stream : h.live)
        if (stream.lease) {
            assert(h.find(stream.epoch) && stream.mask && !(stream.mask & mask));
            mask |= stream.mask;
        }
    assert(mask == h.used && u.bytes <= bridge::budget && u.ns <= periodicNs && u.pipes <= maxPipes);
}
void discovery() {
    Hub h;
    uint32_t epochs[6];
    constexpr unsigned counts[] = {2, 7, 3, 1, 2, 8};
    for (unsigned i = 0; i < 6; i++) {
        epochs[i] = attach(h, i, i);
        assert(h.find(epochs[i])->count == counts[i]);
        invariant(h);
    }
    auto& a = h.find(epochs[0])->options;
    assert(a[0].kind == AudioOut && a[0].packet == 384 && a[0].channels == 2);
    assert(a[1].kind == AudioIn && a[1].packet == 208 && a[1].channels == 1);
    auto& z = h.find(epochs[1])->options;
    assert(z[0].kind == MidiIn && z[1].cable == 1 && z[4].kind == Storage && z[5].kind == AudioIn &&
           z[6].kind == AudioOut && z[6].feedback == 4 && z[6].rate == 48000);
    assert(h.find(epochs[2])->options[2].kind == Panel);
    assert(h.usage().streams == 0 && !h.used);
    assert(h.eligible(epochs[0], 0) == Result::Transport);
    uint32_t e;
    assert(h.attach(42, 8, 1, 2, fixtures[0].config, 0, e) == Result::Devices && !e);
    assert(h.detach(epochs[0]) == Result::Ok);
    assert(h.attach(42, 8, 1, 2, fixtures[1].config, 0, e) == Result::Ok);
    assert(h.find(e)->count == 5 && h.find(e)->skipped); // no UAC2 clock reply
    assert(h.detach(e) == Result::Ok);
    assert(h.attach(42, 8, 1, 2, fixtures[2].config, 0, e) == Result::Ok);
    assert(h.find(e)->count == 4); // APC-shaped, unknown VID:PID
}
void cables() {
    Hub h;
    auto rack = attach(h, 0, 5);
    for (unsigned i = 0; i < 8; i++)
        open(h, rack, i);
    assert(h.usage().pipes == 2 && h.usage().midi == 1 && h.usage().reserved == 2048);
    auto p = attach(h, 1, 2), q = attach(h, 2, 2);
    open(h, p, 0);
    auto panel = open(h, p, 2);
    assert(h.usage().pipes == 4 && h.panel == panel);
    assert(h.eligible(q, 2) == Result::Owner);
    open(h, q, 0); // the second keybed stays generic
    h.close(panel);
    open(h, q, 2);
    assert(h.usage().pipes == 5 && h.usage().midi == 3);
    open(h, attach(h, 3, 4), 0);
    assert(h.eligible(attach(h, 4, 4), 1) == Result::Midi);
    invariant(h);
}
void budgetCases() {
    Hub h;
    h.fullSpeedPlan = true;
    auto a = attach(h, 0, 1), b = attach(h, 1, 1), c = attach(h, 2, 0);
    open(h, a, 5);
    auto held = open(h, a, 6);
    open(h, b, 5);
    auto drop = open(h, b, 6);
    auto u = h.usage();
    assert(u.bytes == 792 && u.ns == 666512 && u.pipes == 6 && u.reserved == 4096);
    uint32_t id;
    assert(h.open(c, 1, id) == Result::Bus && !id);
    assert(h.usage().bytes == 792 && h.complete(held, 12000));
    h.close(drop);
    open(h, c, 1);
    invariant(h);
    assert(h.usage().bytes == 800 && h.active(a, 6)->units == 12000);
    Hub mem;
    for (int i = 0; i < 4; i++)
        open(mem, attach(mem, i, 3), 0);
    auto wait = attach(mem, 4, 3);
    assert(mem.used == 0xffffffffu && mem.open(wait, 0, id) == Result::Memory && !id);
    assert(mem.detach(mem.nodes[1].epoch) == Result::Ok);
    open(mem, wait, 0);
    invariant(mem);
    Hub slots;
    for (unsigned index : {0, 1}) {
        auto e = attach(slots, index, 5);
        for (unsigned j = 0; j < 8; j++)
            open(slots, e, j);
    }
    assert(slots.eligible(attach(slots, 2, 4), 0) == Result::Slots);
    Hub pipes;
    pipes.fullSpeedPlan = true;
    for (int i = 0; i < 4; i++) {
        auto e = attach(pipes, i, 1);
        open(pipes, e, 0);
        open(pipes, e, 2);
    }
    auto x = attach(pipes, 4, 1), y = attach(pipes, 5, 1);
    open(pipes, x, 6);
    open(pipes, y, 6);
    assert(pipes.usage().pipes == 12 && pipes.eligible(x, 5) == Result::Pipes);
}
void churn() {
    Hub h;
    h.fullSpeedPlan = true;
    auto main = attach(h, 3, 1);
    auto lease = open(h, main, 6);
    auto mask = h.used;
    for (unsigned i = 0; i < 2000; ++i) {
        auto e = attach(h, 4, 4);
        uint32_t tmp;
        assert(h.attach(sockets[4], 2, 5, 7, fixtures[3].config, 0, tmp) == Result::Occupied);
        assert(h.attach(42, 5, 5, 7, fixtures[3].config, 0, tmp) == Result::Occupied);
        auto old = open(h, e, 1);
        assert(h.page(old, 0).size() == pageBytes && h.page(old, 1).empty());
        h.page(old, 0)[0] = 127;
        assert(h.complete(old, 1) && h.close(old) == Result::Ok);
        auto current = open(h, e, 1);
        assert(h.page(old, 0).empty() && h.page(current, 0)[0] == 0);
        assert(current != old && !h.complete(old, 1) && h.active(e, 1)->units == 0);
        assert(h.complete(lease, 48));
        assert(h.detach(e) == Result::Ok && h.used == mask && !h.complete(current, 1));
        assert(h.detach(e) == Result::Gone && h.eligible(e, 0) == Result::Gone);
        assert(h.active(main, 6)->lease == lease && h.active(main, 6)->units == (i + 1) * 48);
        invariant(h);
    }
    assert(h.stale == 4000 && h.detach(main) == Result::Ok && h.used == 0 && !h.usage().nodes);
}
void formats() {
    // Out-of-order interface numbers, two one-way MIDI interfaces with
    // different cable counts and a non-APC VID:PID.
    constexpr Byte cfg[] = {9, 2, 52,   0, 2,  1, 0, 128, 50, 9, 4,     3,  0, 1, 1, 3, 0, 0,
                            7, 5, 0x81, 2, 64, 0, 0, 5,   37, 1, 1,     1,  9, 4, 1, 0, 1, 1,
                            3, 0, 0,    7, 5,  2, 2, 64,  0,  0, 4 + 2, 37, 1, 2, 1, 2};
    auto data = std::vector<Byte>(std::begin(cfg), std::end(cfg));
    assert(data[2] == data.size());
    Hub h;
    uint32_t token;
    assert(h.attach(2, 1, 8, 9, data, 0, token) == Result::Ok);
    assert(h.find(token)->count == 3 && h.find(token)->options[2].cable == 1);
    open(h, token, 0);
    open(h, token, 2);
    assert(h.usage().midi == 2);
    auto before = h.used;
    for (auto& f : fixtures) {
        for (size_t n = 0; n < f.config.size(); n++)
            assert(h.attach(3, 2, 1, 2, f.config.first(n), 0, token) == Result::BadConfig);
        for (unsigned i = 0; i < f.config.size(); i++)
            for (unsigned v : {0, 1, 255}) {
                std::vector<Byte> b(f.config.begin(), f.config.end());
                b[i] = Byte(v);
                auto result = h.attach(3, 2, 1, 2, b, 48000, token);
                if (result == Result::Ok)
                    h.detach(token);
                assert(h.used == before && h.usage().nodes == 1);
            }
    }
    data.back() = 0;
    data[data.size() - 3] = 17;
    assert(h.attach(3, 2, 1, 2, data, 0, token) == Result::BadConfig);
}
} // namespace
int main() {
    discovery();
    cables();
    budgetCases();
    churn();
    formats();
    printf("Inventory %zu bytes including %u buffer bytes. 2000 reattachments, 4000 stale completions "
           "rejected.\n",
           sizeof(Hub), pages * pageBytes);
}
