// Two independent CLI replays of a fixed, deterministic pair. The ALSA
// programs do not link this file. No socket, file exchange or USB required.
#include "score.hpp"
#include "bridge.hpp"
#include <cassert>
namespace {
using namespace score;
using namespace r127;
struct Node {
    Trace tr;
    BridgePort port;
    Wire next[Hop]{};
    bool cut = false;
    Node(Take t) : tr(t, t.role == 'A' ? 46 : 91) {
        assert(port.trial(t.role == 'A' ? Role::A : Role::C, t.run, mode(t.matrix)));
        port.source.join(0);
        port.in.enable(t.audio());
        port.out.enable(t.audio());
        for (unsigned j = 0; j < Hop; ++j)
            port.encode(j, next[j], {});
    }
    void tick(int k, const Wire& otherWire) {
        if (tr.take.cut() && k == Cut) {
            cut = true;
            port.source.leave();
        }
        if (!cut) {
            tr.due(k * 1000LL, [&](Msg m) {
                assert(port.source.push(port.here, 0, m.s, m.a, m.b));
                return k * 1000LL;
            });
            if (tr.take.audio()) {
                tr.record(k * 1000LL, 'W', tr.played, 48);
                port.out.receive(&tr.tx[tr.played * 2], 48);
                tr.played += 48;
                const auto n = port.in.transmit(&tr.rx[tr.captured * 2]);
                tr.record(k * 1000LL, 'R', tr.captured, n);
                tr.captured += n;
            }
        }
        Stereo from{}, to{};
        assert(port.decode(k, &otherWire, from));
        port.dest.drain([&](Destination::Msg m) {
            if (!cut)
                tr.midi(k * 1000LL, 'N', m.s, m.a, m.b);
            return true;
        });
        if (!cut) {
            port.out.playback(to);
            port.in.record(from);
        }
        port.encode(k + Hop, next[k % Hop], to);
    }
};
} // namespace
int main(int argc, char** argv) {
    assert(argc == 7);
    Node a({'A', unsigned(atoi(argv[2])), argv[3], argv[4], argv[5]});
    Node c({'C', unsigned(atoi(argv[2])), argv[3], argv[4], argv[5]});
    for (int k = 0; k < a.tr.take.duration(); k++) {
        const auto w = a.next[k % Hop];
        a.tick(k, c.next[k % Hop]);
        c.tick(k, w);
    }
    auto& local = argv[1][0] == 'A' ? a : c;
    assert(!local.port.in.faults && !local.port.out.faults);
    local.tr.save(argv[6], "MODEL");
}
