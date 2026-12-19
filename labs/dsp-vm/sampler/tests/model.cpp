// Event-clock simulation with actual MMI region metadata. No source audio required.
// Build the active sample windows in SRAM. Model a larger, optional off-chip
// cache with an LRU over exactly the same range requests. All costs in us.
#include "instrument.hpp"
#include <iostream>
#include <fstream>
#include <vector>
#include <unordered_map>
#include <cassert>
using namespace samples;
static Instrument player;
static std::vector<unsigned> costs;
static uint8_t tone[PageBytes];
static void run(const std::vector<uint8_t> &image, unsigned pages, unsigned external, unsigned keys,
                unsigned delay) {
    auto &v = player;
    assert(v.load(image.data(), image.size(), 0, pages));
    v.limit = 16;
    v.lookahead = 5;
    auto &c = v.cache;
    unsigned disk = 0, hits = 0, total = 0;
    std::unordered_map<uint64_t, unsigned> lru;
    auto ring = [&](Request q) {
        unsigned long long id = (uint64_t(q.file) << 32) | q.offset;
        total++;
        if (lru.contains(id)) {
            lru[id] = total;
            hits++;
            return 60u;
        }
        if (external) {
            if (lru.size() == external)
                lru.erase(std::min_element(lru.begin(), lru.end(),
                                           [](auto &a, auto &b) { return a.second < b.second; }));
            lru[id] = total;
        }
        ++disk;
        if (!costs.empty())
            return costs[(disk - 1) % costs.size()];
        return (disk % 83 == 0 && delay) ? 9000u : delay;
    };
    assert(c.prime(v.index, pages / 2, [](Request q, uint8_t *d) {
        memset(d, 0, q.size);
        return true;
    }));
    unsigned first = 0, now = 0, ready = 0, previous = 0;
    const int intervals[] = {0, 4, 7, 12, -5, -12, 16, 19};
    for (unsigned k = 0; k < 2; k++) {
        v.silence();
        for (unsigned i = 0; i < keys; i++)
            v.note(60 + intervals[i], 100);
        for (unsigned block = 0; block < 640; ++block) {
            unsigned deadline = now + 1333;
            unsigned guard = 0;
            while (v.request()) {
                if (!ready)
                    ready = now + ring(c.request);
                if (ready > deadline)
                    break;
                now = ready;
                ready = 0;
                assert(c.supply(tone, c.request.size));
                if (++guard > 128) {
                    std::cout << "THRASH ";
                    break;
                }
            }
            now = deadline;
            v.tick();
            if (!first && v.stats.starved)
                first = 1 + 640 * k + block;
        }
        std::cout << disk - previous << " ";
        previous = disk;
    }
    std::cout << hits << " " << v.stats.starved << " " << first << "\n";
}
int main(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "model INDEX [fixed-us [latency-file]]\n";
        return 1;
    }
    if (argc > 3) {
        std::ifstream log(argv[3]);
        unsigned us;
        while (log >> us)
            costs.push_back(us);
        assert(!costs.empty());
    }
    std::ifstream src(argv[1], std::ios::binary);
    std::vector<uint8_t> image{std::istreambuf_iterator<char>(src), {}};
    std::cout << "pages cacheKiB keys page_us firstReads secondReads cacheHits starved firstBlock\n";
    for (unsigned pages : {56u, 112u})
        for (unsigned ext : {0u, 4032u})
            for (unsigned keys : {1u, 2u, 3u, 4u, 6u, 8u}) {
                unsigned delay = argc > 2 ? atoi(argv[2]) : 1500;
                std::cout << pages << " " << ext * 2 << " " << keys << " "
                          << (costs.empty() ? int(delay) : -1) << " ";
                run(image, pages, ext, keys, delay);
            }
    std::cout << "Engine bytes " << sizeof(player) << std::endl;
}
