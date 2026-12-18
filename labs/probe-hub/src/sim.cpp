// The PC, WASM and stock-board teaching builds use this same fake electrical layer.
#include "core.hpp"
#include "probe.h"
#include <cstdio>
#include <cstring>

unsigned dap_execute(hub::Hub &, hub::Packet &, uint8_t *);
namespace {
struct Sim : hub::Device {
    unsigned route[3] = {1, 2, 3}, access = 0, writes[3]{}, boots[3]{};
    unsigned power = 7;
    void release() override { access = 0; }
    bool pending() const override { return false; }
    bool reset(unsigned n, bool) override {
        if (!(power & (1u << (n - 1))))
            return false;
        ++boots[route[n - 1] - 1];
        return true;
    }
    bool uart(unsigned n, bool on) override {
        ports[n - 1].enabled = on;
        return true;
    }
    void resources(char *out, size_t cap) const override { snprintf(out, cap, "mode=sim"); }
    unsigned now() const override { return 0; }
} board;
hub::Hub h(board);
bool gone;
char buf[448];
} // namespace
void swd_setup() {}
void swd_start(unsigned s) { board.access = s; }
void swd_release() { board.release(); }
bool swd_reset(unsigned s, bool run) { return board.reset(s, run); }
unsigned swd_command(const uint8_t *b, uint8_t *r) {
    r[0] = b[0];
    r[1] = 0;
    if (b[0] == 2)
        r[1] = 1;
    if (b[0] == 8 && board.access) {
        unsigned n = board.route[board.access - 1];
        if (board.power & (1u << (n - 1)))
            ++board.writes[n - 1];
        else
            r[1] = 0xff;
    }
    return 2;
}
extern "C" unsigned value(unsigned k) {
    unsigned values[] = {h.slot,          h.active,        h.count,        h.stale,
                         h.epoch,         h.rejects,       gone,           board.writes[0],
                         board.writes[1], board.writes[2], board.boots[0], board.boots[1],
                         board.boots[2],  board.power};
    return k < sizeof values / sizeof values[0] ? values[k] : 0;
}
extern "C" const char *simulate(const char *line) {
    uint8_t connect[] = {2, 1}, queue[] = {0x7e, 1, 8, 0, 0x1e, 0, 0, 0}, finish[] = {3};
    auto packet = [](const uint8_t *bytes, unsigned n) {
        if (!h.enqueue(bytes, n, h.epoch))
            return false;
        hub::Packet p;
        while (h.pop(p)) {
            uint8_t reply[64]{};
            if (!dap_execute(h, p, reply) || reply[1] == 0xff)
                return false;
        }
        return true;
    };
    if (!strcmp(line, "CONNECT")) {
        if (gone || h.active || !h.slot)
            return "ERR SELECT_IDLE_SLOT";
        return packet(connect, sizeof connect) && h.active ? "OK CONNECT" : "ERR CONNECT";
    }
    if (!strcmp(line, "QUEUE")) {
        if (gone || !h.active || h.count >= h.depth - 1)
            return "ERR NO_SESSION_OR_FULL";
        return packet(queue, sizeof queue) ? "OK QUEUE deferred" : "ERR QUEUE";
    }
    if (!strcmp(line, "HANDOFF")) {
        if (!h.active || gone)
            return "ERR NO_SESSION";
        gone = true;
        return "OK CLIENT_LOST selection_locked=1";
    }
    if (!strcmp(line, "FINISH")) {
        if (!h.active || gone)
            return "ERR NO_SESSION";
        return packet(finish, 1) ? "OK FINISH" : "ERR FINISH";
    }
    if (!strcmp(line, "UNPLUG")) {
        h.lost();
        gone = false;
        return "OK LINK_RESET selection=none";
    }
    if (!strncmp(line, "POWER ", 6) && line[6] >= '1' && line[6] <= '3' && !line[7]) {
        board.power ^= 1u << (line[6] - '1');
        return "OK POWER simulated";
    }
    h.command(line, buf, sizeof buf);
    if (!strcmp(line, "RELEASE FORCE"))
        gone = false;
    if (h.action != hub::Action::none) {
        h.lost();
        gone = false;
    }
    return buf;
}
#ifdef SIM_TEST
#include <cassert>
#include <initializer_list>

static void check_packets() {
    uint8_t out[64]{};
    auto packet = [](std::initializer_list<uint8_t> bytes) {
        hub::Packet p{h.epoch, (uint8_t)h.slot, (uint8_t)bytes.size(), {}};
        memcpy(p.data, bytes.begin(), bytes.size());
        return p;
    };
    auto rejected = [&](std::initializer_list<uint8_t> bytes) {
        auto p = packet(bytes);
        unsigned prior = h.rejects;
        assert(dap_execute(h, p, out) <= sizeof out && h.rejects == prior + 1);
        assert(!board.writes[0] && !board.writes[1] && !board.writes[2]);
    };
    rejected({2, 1});
    rejected({8, 0, 1, 2, 3, 4});
    simulate("SELECT 1");
    rejected({0x10, 0, 0x80, 0, 0, 0, 0});
    simulate("CONNECT");
    rejected({0x7f});
    rejected({0x7f, 2, 8, 0, 1, 2, 3, 4, 0x12, 16, 1}); // Truncated second command
    rejected({0x7f, 2, 8, 0, 1, 2, 3, 4, 3});           // Lifecycle change in a group
    rejected({6, 0, 16, 0, 2});                         // Reply too large
    rejected({6, 0, 15, 0, 0});                         // Write payload missing
    rejected({5, 0, 1, 0x12, 1, 2, 3});                 // Truncated match value
    rejected({0x1d, 8, 128, 128, 128, 128, 128, 128, 128, 128});
    rejected({0x11, 0, 0, 0, 0});
    rejected({0x10, 0, 0, 255, 255, 255, 255});
    rejected({0x12, 0, 0});
    auto old = packet({8, 0, 1, 2, 3, 4});
    simulate("RELEASE FORCE");
    simulate("SELECT 2");
    simulate("CONNECT");
    assert(!dap_execute(h, old, out) && !board.writes[1]);
    simulate("RELEASE FORCE");
}

int main() {
    check_packets();
    for (unsigned i = 0; i < 3000; i++) {
        simulate("SELECT 1");
        simulate("CONNECT");
        simulate("QUEUE");
        simulate("HANDOFF");
        assert(!strcmp(simulate("SELECT 2"), "ERR BUSY"));
        simulate(i % 2 ? "UNPLUG" : "RELEASE FORCE");
        simulate("SELECT 2");
        simulate("CONNECT");
        simulate("FINISH");
        assert(!board.writes[1] && !board.writes[0]);
    }
    simulate("POWER 3");
    assert(!strcmp(simulate("RESET 3"), "ERR BUSY"));
    simulate("DESELECT");
    assert(!strcmp(simulate("RESET 3"), "ERR NO_TARGET"));
    assert(!board.boots[2]);
    for (int swapped = 0; swapped < 2; swapped++) {
        board.route[0] = swapped ? 2 : 1;
        board.route[1] = swapped ? 1 : 2;
        unsigned before = board.writes[0];
        simulate("SELECT 1");
        simulate("CONNECT");
        simulate("QUEUE");
        simulate("FINISH");
        bool matches = board.writes[0] == before + 1 && board.writes[1] == 0;
        assert(matches == !swapped);
    }
    puts("3000 interrupted sessions, unpowered slot and deliberately swapped mapping detected");
}
#endif
