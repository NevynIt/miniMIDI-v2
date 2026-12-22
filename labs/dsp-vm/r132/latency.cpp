#include "reader.hpp"
#include "concert.hpp"
#include <algorithm>
#include <chrono>
#include <thread>
#include <atomic>
#include <cassert>
#include <cstdio>
using namespace atlas;
using Clock = std::chrono::steady_clock;
using Ns = std::chrono::nanoseconds;

namespace {
long now() { return std::chrono::duration_cast<Ns>(Clock::now().time_since_epoch()).count(); }
struct Delayed : Reader {
    std::atomic<bool> stall{false}, blocked{false};
    bool fetch(const char *name, void *dest, unsigned n) {
        if (stall) {
            blocked = true;
            stall.wait(true);
        }
        return Reader::fetch(name, dest, n);
    }
};
} // namespace

void asynchronous() {
    Delayed m;
    Concert c;
    auto &p = c.player;
    auto &b = p.bank;
    assert(c.start(m) == Status::Ok && b.commit(0));
    for (auto key : {62, 65, 69})
        assert(p.note(key, 85));
    unsigned late = 0;
    long worst = 0;
    for (unsigned test = 0; test < 3; test++) {
        // Unblock a real FatFs read after the old voices render 75 ticks.
        assert(b.request(127, 10) == Status::Ok);
        auto ticket = b.begin();
        assert(ticket.id == 129);
        m.blocked = false;
        m.stall = true;
        Status result{};
        std::thread worker([&] { result = b.stage.get(m, ticket.id); });
        while (!m.blocked)
            std::this_thread::yield();
        const auto start = Clock::now();
        for (unsigned k = 0; k < 75; k++) {
            assert(!b.commit(k) && b.service(m) == Status::Busy);
            if (k == 10 && test == 0) {
                assert(b.cancel() == Status::Cancelled && b.request(127, 10) == Status::Ok);
            }
            if (k == 10 && test == 1)
                p.panic();
            if (k == 10 && test == 2)
                assert(p.note(72, 90));
            int32_t sum[48]{};
            auto t = now();
            p.render(sum, 48);
            auto elapsed = now() - t;
            worst = std::max(worst, elapsed);
            late += elapsed > 1000000;
            bool silent = std::all_of(sum, sum + 48, [](int32_t x) { return x == 0; });
            assert(silent == (test == 1 && k >= 10));
            std::this_thread::sleep_until(start + std::chrono::milliseconds(k + 1));
        }
        m.stall = false;
        m.stall.notify_one();
        worker.join();
        assert(result == Status::Ok);
        auto rc = b.finish(ticket, result);
        if (test < 2) {
            assert(rc == Status::Cancelled && !b.commit(75) && b.find(129) == None);
            b.cancel();
            if (test == 1) {
                b.muted = false;
                for (auto key : {62, 65, 69})
                    assert(p.note(key, 85));
            }
        } else {
            assert(rc == Status::Ok && b.commit(75) && p.note(76, 92));
            assert(b.program(p.v[3].slot) == 0 && b.program(p.v[4].slot) == 127);
        }
    }
    printf("Threaded FatFs stall 3 x 75 ticks, same-ID retry + panic discarded stale work, late handover OK. "
           "Render max %.3f us, misses %u/225\n",
           worst / 1000., late);
}
namespace {
constexpr unsigned Trials = 101;
struct Cost {
    long request, root, depends, link, activate, first, whole;
};
Cost measure(Player &p, Reader &m, unsigned id) {
    auto &b = p.bank;
    auto t = now();
    assert(b.request(id, 0) == Status::Ok);
    auto request = now() - t;
    long root = 0, depends = 0, link = 0;
    while (!b.ready) {
        auto ticket = b.begin();
        auto a = now();
        auto rc = b.stage.get(m, ticket.id);
        auto read = now() - a;
        (ticket.id >= 2 ? root : depends) += read;
        a = now();
        assert(b.finish(ticket, rc) == Status::Ok);
        link += now() - a;
    }
    auto a = now();
    assert(b.commit(0));
    auto activate = now() - a;
    a = now();
    int32_t sum[Frames]{};
    assert(p.note(62, 96));
    p.render(sum, Frames);
    auto first = now() - a;
    auto whole = now() - t;
    assert(!sum[0] && sum[1]);
    p.panic();
    b.muted = false;
    return {request, root, depends, link, activate, first, whole};
}
} // namespace
void costs() {
    Reader m;
    Cost trial[3][Trials];
    for (unsigned i = 0; i < Trials; ++i) {
        Player p;
        auto &b = p.bank;
        assert(b.stage.open(m) == Status::Ok);
        trial[0][i] = measure(p, m, 0);
        trial[1][i] = measure(p, m, 0);
        for (unsigned j = 1; j <= 62; j++)
            measure(p, m, j);
        assert(b.find(2) == None);
        trial[2][i] = measure(p, m, 0);
    }
    auto file = fopen("latency.csv", "w");
    assert(file);
    fprintf(file, "case,stat,request_ns,root_fetch_check_ns,dependencies_fetch_check_ns,place_link_ns,commit_"
                  "ns,first_block_ns,total_ns\n");
    const char *names[] = {"empty", "hit", "revisit"};
    const char *stats[] = {"p50", "p95", "max"};
    unsigned pos[] = {50, 95, 100};
    for (unsigned i = 0; i < 3; i++)
        for (unsigned q = 0; q < 3; q++) {
            fprintf(file, "%s,%s", names[i], stats[q]);
            for (auto field : {&Cost::request, &Cost::root, &Cost::depends, &Cost::link, &Cost::activate,
                               &Cost::first, &Cost::whole}) {
                std::sort(trial[i], trial[i] + Trials, [&](auto &a, auto &b) { return a.*field < b.*field; });
                fprintf(file, ",%ld", trial[i][pos[q]].*field);
            }
            fprintf(file, "\n");
        }
    assert(!fclose(file));
}
