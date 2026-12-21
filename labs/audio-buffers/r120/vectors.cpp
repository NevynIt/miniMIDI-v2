#include "adapter.hpp"
#include "control.hpp"
#include <cassert>
#include <cstdio>
using namespace r120;
constexpr Plan plan{7, 9, 13, {11, 22, 33}};
constexpr Peer a = plan.peer(Role::A), b = plan.peer(Role::B), c = plan.peer(Role::C);

struct Copy {
    unsigned resets = 0;
    void reset() { ++resets; }
    bool process48(const Work &work, Stereo &out) {
        out = work.send;
        return true;
    }
};
int main(int argc, char **argv) {
    static_assert(pin(Role::A) == 4 && pin(Role::C) == 5 && pin(Role::B) == 6 && !pin(Role::D));
    Wire w, other;
    Stereo x{}, y{};
    x.pcm[0] = -32768;
    x.pcm[1] = 32767;
    x.pcm[94] = 1234;
    x.pcm[95] = -5678;
    Batch notes{};
    assert(notes.append({0, 2, 123, 3, 0x90, 62, 90}));
    assert(notes.append({47, 2, 123, 3, 0x80, 62, 0}));
    assert(!notes.append({46, 2, 123, 3, 0x90, 1, 1}));
    assert(!notes.append({48, 2, 123, 3, 0x90, 1, 1}));
    w.begin(a, 100);
    assert(w.put(Send, x) && w.put(Bridge, x) && w.midi(Notes, notes) && w.midi(Computer, notes));
    Message offer{1, 3, Role::C, 1001, 128, {1, 2, 255}}, reply{};
    assert(putMessage(w, offer) && !putMessage(w, offer));
    w.seal();
    Input in(&w, a, 100);
    assert(in.ok() && in.has(Send) && !in.has(Main));
    assert(w.data[0] == 0x000212c0 && w.data[2] == 0x80007fff && w.data[379] == 0x04d2e9d2);
    assert(getMessage(in, Role::C, reply) && reply.payload[2] == 255 && reply.apply == 128);
    assert(!getMessage(in, Role::B, reply) && !reply.bytes);
    Copy copy;
    other.begin(c, 103);
    assert(process48(copy, work(in, 100), other));
    other.seal();
    Input ret(&other, c, 103);
    assert(ret.ok() && ret.origin() == 100 && ret.read(Main, y) && !std::memcmp(&x, &y, sizeof y));
    assert(ret.number() == 103);
    if (argc == 2) {
        FILE *f = std::fopen(argv[1], "wb");
        assert(f);
        for (auto block : {&w, &other})
            for (auto word : block->data)
                for (int n = 24; n >= 0; n -= 8)
                    assert(fputc(int((word >> n) & 255), f) != EOF);
        assert(!fclose(f));
    }
    Batch received;
    assert(bridge(Role::C, in, Matrix::Swap, y, received));
    assert(y.pcm[0] == 32767 && y.pcm[1] == -32768 && y.pcm[94] == -5678 && y.pcm[95] == 1234);
    assert(received.count == 2 && received.events[1].offset == 47);
    assert(!bridge(Role::A, in, Matrix::Straight, y, received) && !received.count);
    other.begin(b, 103);
    assert(!other.put(Bridge, x) && !other.midi(Computer, notes));
    other.begin(c, 0);
    assert(!other.put(Main, x) && other.put(Bridge, x));
    other.seal();
    assert(Input(&other, c, 0).ok());
    assert(w.inspect(c, 100) == Result::Source);
    assert(w.inspect(a, 101) == Result::Number);
    for (unsigned bit = 0; bit < 8 * sizeof(Wire); ++bit) {
        other = w;
        other.data[bit / 32] ^= 1u << (bit % 32);
        assert(other.inspect(a, 100) != Result::Ok);
    }
    for (unsigned ch : {1u, 15u, 10u, 12u}) {
        other = w;
        other.set(40, ch, 1);
        other.seal();
        Input bad(&other, a, 100);
        if (ch < 2 || ch == 15)
            assert(!bad.ok());
        if (ch == 10)
            assert(!bad.read(Notes, received) && !received.count);
        if (ch == 12)
            assert(!getMessage(bad, Role::C, reply));
    }
    other = w;
    other.put32(10, 0, 101);
    other.seal();
    assert(other.inspect(a, 100) == Result::Origin);
    auto stale = a;
    for (unsigned n = 0; n < 4; ++n) {
        stale = a;
        if (!n)
            ++stale.run;
        if (n == 1)
            ++stale.boot;
        if (n == 2)
            ++stale.revision;
        if (n == 3)
            ++stale.epoch;
        Input bad(&w, stale, 100);
        assert(!bad.ok());
        y = x;
        assert(!bad.read(Send, y));
        for (auto v : y.pcm)
            assert(!v);
    }
    other.begin(c, 103);
    assert(!process48(copy, work(Input(nullptr, a, 100), 100), other) && copy.resets == 1);
    Gate gate;
    assert(gate.muted() && gate.play(plan));
    other.begin(c, 100, true, true);
    assert(!other.put(Main, x));
    other.seal();
    Input p(&other, c, 100), none(nullptr, b, 100);
    assert(!gate.allow(plan, in, none, p) && !gate.allow(plan, in, none, none) && !gate.play(plan));
    auto next = plan;
    ++next.epoch;
    assert(gate.play(next));
    assert(Input(&w, next.peer(Role::A), 100).result == Result::Epoch);
    Burst q;
    for (int j = 0; j < 64; j++)
        assert(q.push({47, 2, 123, 3, 0x90, uint8_t(j), 90}));
    assert(!q.push(notes.events[0]));
    for (unsigned j = 0; j < 8; j++) {
        auto batch = q.take();
        assert(batch.count == 8 && batch.loss == 1 && batch.events[7].a == 8 * j + 7 &&
               batch.events[7].offset == (j ? 0 : 47));
    }
    assert(q.spilled == 56 && !q.take().count);
    q.push(notes.events[0]);
    q.clear();
    assert(!q.take().count);
    printf("R120 v1 vectors OK, 12288 single-bit corruptions rejected, A100 check=%08x\n",
           w.check());
}
