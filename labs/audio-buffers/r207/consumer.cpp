#include "memory.h"
#include <cassert>
#include <thread>

// One writer publishes whole blocks while another core may sample them.
int main() {
    alignas(64) mm_cell data[2];
    mm_arena arena{};
    mm_track track{};
    assert(mm_init(&arena, data, 2) && mm_bind(&arena, &track, 2, 1, 0));
    std::thread producer([&] {
        for (int i = 1; i <= 10000; ++i) {
            mm_write w{};
            while (!mm_writer(&track, &w))
                std::this_thread::yield();
            auto p = mm_output(&w, 0);
            for (unsigned j = 0; j < FW_FRAMES; ++j)
                p[j] = i;
            mm_publish(&w);
        }
    });
    int last = 0;
    while (last < 10000) {
        mm_read r{};
        if (!mm_reader(&track, &r)) {
            std::this_thread::yield();
            continue;
        }
        auto p = mm_input(&r, 0);
        assert(p[0] >= last);
        last = p[0];
        for (unsigned j = 1; j < FW_FRAMES; ++j)
            assert(p[j] == last);
        mm_release(&r);
    }
    producer.join();
}
