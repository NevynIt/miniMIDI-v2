#include "rig.cpp"
#include <algorithm>
#include <chrono>
#include <vector>

static unsigned writes() {
    unsigned sum = 0;
    for (auto v : board.writes)
        sum += v;
    return sum;
}
static void check_routes() {
    assert(issue("SELFTEST") && strstr(reply, "pins=16"));
    assert(issue("INFO") && strstr(reply, "proto=2"));
    assert(issue("PINS 4") && strstr(reply, "swclk=28 swdio=29 tx=26 rx=27"));
    assert(!issue("PINS 5") && !issue("SELECT 1") && !issue("SELECT 4 0"));
    assert(!issue("UART 4 ON") && !issue("UART 4 ON 1"));
    assert(!issue("ATTACH 1 SWD 1234") && !issue("ATTACH 1 UART 0000000000000000"));
    assert(!issue("ATTACH 1 SWD FFFFFFFFFFFFFFFF") && !issue("ATTACH 1 SWD 00000000000000ff"));
    assert(!issue("RESET 1") && !issue("RESET 4"));
    uint8_t out[64]{};
    assert(packet(transfer, sizeof transfer, out) == 3 && out[2] == 8 && !board.route);
    // Physical detection is outside this rehearsal. Fail closed on unknown
    // power, another family's label, a repeated UID, or a one-digit mismatch.
    board.power[0] = false;
    assert(!commission(1, labels[0]));
    board.power[0] = true;
    auto wrong = labels[0];
    wrong.family = 2040;
    assert(!commission(1, wrong));
    assert(!commission(2, labels[2]));
    assert(commission(1, labels[0]));
    assert(!issue("ATTACH 2 SWD %s", labels[0].uid) && strstr(reply, "DUPLICATE"));
    act(0, 0, 0);
    for (unsigned i = 1; i <= 4; ++i)
        assert(readout(i, 2) && !strcmp(uid(i), labels[i - 1].uid));
    assert(!selectPort(tickets[3]) && !issue("SELECT 4 %u", tickets[3].generation));
    assert(!strcmp(reply, "ERR UART_ONLY") && !board.route);
    assert(selectPort(tickets[1]));
    board.waiting = true;
    assert(!issue("DESELECT"));
    board.waiting = false;
    assert(!selectPort(tickets[2]) && board.route == 2);
    const uint8_t reset[] = {10};
    assert(packet(reset, 1, out) == 2 && out[1] == 0xff);
    Permit old = tickets[1];
    const unsigned epoch = h.epoch;
    assert(request(old, true) && h.count == 1 && !h.ready);
    swap(2, 3);
    assert(!h.slot && !board.route && !h.count && h.stale == 1);
    assert(!issue("UART 2 ON %u", old.generation));
    assert(!issue("SELECT 2 %u", old.generation));
    assert(!selectPort(old));
    assert(selectPort(tickets[1]));
    assert(!request(old, false) && !h.enqueue(transfer, sizeof transfer, epoch));
    assert(!writes());
    // Still powered, same family, UID changed between planning and execution.
    auto other = board.plug[1];
    board.plug[1] = 1;
    assert(!request(tickets[1], false));
    board.plug[1] = other;
    hub::Packet held;
    assert(h.enqueue(transfer, sizeof transfer, h.epoch) && h.pop(held));
    assert(issue("RELEASE FORCE"));
    assert(selectPort(tickets[1]));
    assert(!dap_execute(h, held, out) && !writes());
    for (unsigned j = 0; j < h.depth; ++j)
        assert(request(tickets[1], true));
    assert(!request(tickets[1], true) && !finish());
    assert(issue("RELEASE FORCE") && !h.count && !board.route);
    // Replug the same UID. Check that the old attachment cannot reactivate it.
    old = tickets[1];
    unplug(2);
    assert(commission(2, old.expected));
    assert(!selectPort(old) && !issue("SELECT 2 %u", old.generation));
    assert(selectPort(tickets[1]) && request(tickets[1], true) && finish());
    assert(writes() == 1 && board.writes[2] == 1);
    act(10, 2, 0);
    assert(!h.slot && !h.active && !board.route);
    // Rotate all four physical identities through every position. Each
    // permutation includes two YDs, one WeAct and a UART-only compute Zero.
    unsigned seen[4]{};
    for (unsigned round = 0; round < 4; ++round) {
        for (unsigned n = 1; n <= 4; ++n) {
            unsigned id = board.plug[n - 1];
            seen[n - 1] |= 1u << id;
            if (id == 3) {
                assert(!selectPort(tickets[n - 1]));
                continue;
            }
            assert(selectPort(tickets[n - 1]));
            assert(h.slot == n && board.route == n && h.active);
            assert(request(tickets[n - 1], false));
            act(10, n, 0);
            assert(!h.slot && !board.route);
        }
        for (unsigned n = 1; n <= 3; ++n)
            swap(n, n + 1);
    }
    for (unsigned mask : seen)
        assert(mask == 15);
    assert(!board.writes[3] && writes() == 13);
    assert(selectPort(tickets[0]) && request(tickets[0], true));
    old = tickets[0];
    act(4, 0, 0);
    for (unsigned n = 1; n <= 4; ++n)
        assert(!board.ports[n - 1].enabled && !h.attached[n - 1].generation);
    assert(!h.slot && !h.active && !h.count && !board.route);
    act(0, 0, 0);
    assert(!selectPort(old) && writes() == 13 && h.stale == 12);
    printf("16 target/port placements, 12 valid debug routes, 4 UART-only refusals. "
           "Full UID, family, power, duplicate, replug, stale and lost-owner checks "
           "passed.\n");
    printf("13 expected model writes, 0 to UART-only, 0 wrong target. Stale DAP "
           "packets %u.\n",
           h.stale);
}

static void stress(unsigned stall) {
    constexpr unsigned duration = 60000, budget = 50000000;
    using Clock = std::chrono::steady_clock;
    std::vector<uint64_t> latency;
    latency.reserve(duration);
    unsigned cycles = 0, timeouts = 0, prior = writes();
    for (unsigned i = 0; i < 4; ++i) {
        board.ports[i].rx = board.ports[i].tx = board.ports[i].dropped = 0;
        board.streams[i].peak = 0;
    }
    unsigned ports[4]{}, count = 0;
    for (unsigned n = 1; n <= 4; ++n)
        if (tickets[n - 1].expected.debug)
            ports[count++] = n;
    assert(count == 3);
    printf("SWD rotation P%u P%u P%u. ", ports[0], ports[1], ports[2]);
    for (unsigned ms = 0; ms < duration; ++ms) {
        unsigned n = ports[(ms / 100) % count];
        if (ms % 100 == 0) {
            assert(selectPort(tickets[n - 1]));
            ++cycles;
        }
        if (ms % 100 == 20)
            assert(request(tickets[n - 1], true));
        if (ms % 100 == 40)
            assert(finish());
        if (ms % 100 == 99) {
            act(10, n, 0);
            assert(!h.slot && !board.route);
        }
        board.advance(ms >= 30000 && ms < 30000 + stall ? 4 : 0);
        auto start = Clock::now();
        assert(issue(ms % 2 ? "STATUS" : "DIAG 4"));
        auto ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
        latency.push_back(ns);
        timeouts += ns > budget;
    }
    board.drain();
    std::sort(latency.begin(), latency.end());
    assert(cycles == 600 && prior + cycles == writes() && !timeouts);
    printf("60 s, 115200 8N1, port 4 reader stall %u ms. 600 debug sessions. "
           "Control p99/max %llu/%llu ns, %u over 50 ms.\n",
           stall, (unsigned long long)latency[duration * 99 / 100 - 1],
           (unsigned long long)latency.back(), timeouts);
    for (unsigned i = 0; i < 4; ++i) {
        const auto &s = board.ports[i];
        auto &stream = board.streams[i];
        // A blocked reader inherits the previous millisecond of arrivals.
        // Count whole bytes from the last successful poll to the first recovery.
        auto arrivals = [](uint64_t t) {
            return unsigned((t * 1000 / 75) * 75 * 115200 / 10000000);
        };
        unsigned pending = arrivals(30000 + stall) - arrivals(29999);
        unsigned expectedDrop = i == 3 && pending > 2048 ? pending - 2048 : 0;
        printf(" P%u tx %u rx %u delivered %u overflow %u mismatches %u peak %u\n", i + 1, s.tx,
               s.rx, stream.delivered, s.dropped, stream.mismatches, stream.peak);
        assert(s.enabled && s.tx == 691200 && s.rx == 691200 && s.dropped == expectedDrop);
        assert(!stream.mismatches && stream.delivered + s.dropped == s.rx);
        assert(stream.checked == s.tx && stream.sent == s.tx);
        assert(stream.flow.rx.size() == 0 && stream.flow.tx.size() == 0);
        stream.discard(board.ports[i]);
    }
}
int main() {
    check_routes();
    stress(0);
    swap(4, 1);
    stress(100);
    swap(1, 2);
    stress(250);
    act(4, 0, 0);
    assert(!h.slot && !h.count && !h.active);
    for (auto &p : board.ports)
        assert(!p.enabled);
    assert(issue("BOOTSEL") && h.action == hub::Action::bootsel);
    puts("Simulated release and control BOOTSEL passed.");
}
