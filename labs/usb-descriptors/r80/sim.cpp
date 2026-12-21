// Only ordinary files and the two PTY master fds created by check.py. No USB APIs.
#include "protocol.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <poll.h>
#include <string>
#include <unistd.h>
#include <vector>

using namespace r80;
using std::string;
constexpr char uid[] = "0102030405060708";
struct Nor {
    std::vector<Byte> mem;
    int tear = -1;
    unsigned writes{};
    explicit Nor(const char* path) : mem(0x400000) {
        std::ifstream file(path, std::ios::binary);
        assert(file.read(reinterpret_cast<char*>(mem.data()), mem.size()));
    }
    const Byte* at(unsigned off) const { return &mem.at(off); }
    bool write(unsigned off, const Byte* src, unsigned length, bool erase) {
        assert(off % page == 0 && length % page == 0 && length <= sector && off + length <= mem.size());
        assert(off >= meta(0) && (off < 0x1f0000 || off >= base(1)) && off < base(1) + capacity);
        ++writes;
        if (erase) {
            assert(off % sector == 0);
            std::fill_n(mem.data() + off, sector, 0xff);
        }
        for (unsigned i = 0; i < length; i++) {
            if (int(i) == tear) {
                tear = -1;
                return false;
            }
            assert(mem[off + i] == 0xff);
            mem[off + i] = src[i];
        }
        return true;
    }
};
using Server = Receiver<Nor>;

string send(Server& r, unsigned port, const string& cmd, uint32_t now = 0) {
    Line line{};
    for (auto c : cmd)
        assert(!line.push(c, now));
    assert(line.push('\n', now));
    const auto* reply = r.dispatch(port, line, now);
    return reply ? reply : "";
}
string data(const Byte* src, unsigned pos = 0) {
    char sum[10];
    snprintf(sum, sizeof sum, "%08x", unsigned(crc(src, sector)));
    char body[sector * 2 + 1];
    hex(body, src, sector);
    return "!R80 DATA " + std::to_string(pos) + " " + sum + " " + body;
}
string begin(const Byte* src, unsigned length) {
    Byte digest[32];
    assert(mbedtls_sha256_ret(src, length, digest, 0) == 0);
    char hash[65];
    hex(hash, digest, 32);
    return "!R80 BEGIN B " + std::to_string(length) + " " + hash + " " + uid;
}

void faults(const Nor& factory) {
    BootHealth gate{true, 0, 0};
    for (unsigned t = 0; t < 2000; t += 100)
        assert(gate.tick(t, 2000, true) == Health::wait);
    assert(gate.tick(2000, 250000, true) == Health::wait);
    assert(gate.tick(2100, 1200, false) == Health::wait);
    assert(gate.tick(4100, 1200, true) == Health::wait); // foreground gap restarts the window
    for (unsigned t = 4200; t < 6100; t += 100)
        assert(gate.tick(t, 1200, true) == Health::wait);
    assert(gate.tick(6100, 1200, true) == Health::confirm);
    gate.trialBoot = false;
    assert(gate.tick(6101, 1200, true) == Health::feed);
    assert(gate.tick(6102, 300000, true) == Health::wait);
    assert(gate.tick(6103, 0, false) == Health::wait);
    std::cout << "Boot gate: stale audio, foreground gap, setup failure, 2 s trial and feed passed\n";
    for (auto p : {usbPort, uartPort}) {
        unsigned other = 3 - p;
        Nor flash = factory;
        Banks<Nor> banks{flash};
        assert(banks.choose() == 0 && banks.confirmed(0));
        auto b = banks.read(1);
        auto src = factory.at(base(1));
        string start = begin(src, b.length);
        Server rx{banks, 0, uid};
        assert(send(rx, p, "BOOTSELx") == "");
        assert(send(rx, p, "eval print(123)") == "");
        assert(send(rx, p, "!R80 REBOOT garbage") == "R80 ERR idle\n");
        assert(send(rx, p, "\1BOOTSEL") == "R80 ERR frame\n");
        assert(send(rx, p, string(9000, '0') + "REBOOT") == "R80 ERR frame\n");
        Line idle{};
        assert(!idle.push('R', 0) && !idle.push('E', 2101) && idle.bad);
        assert(send(rx, p, start + "0") == "R80 ERR target\n");
        auto active = start;
        active[11] = 'A';
        assert(send(rx, p, active) == "R80 ERR target\n");
        assert(send(rx, p, "!R80 BEGIN B 99999999999 0 " + string(uid)) == "R80 ERR target\n");
        assert(send(rx, p, start) == "R80 READY B\n");
        assert(send(rx, other, start) == "R80 ERR busy\n");
        assert(send(rx, other, "BOOTSEL") == "R80 ERR busy\n");
        assert(send(rx, other, "!R80 ABORT") == "R80 ERR busy\n");
        assert(send(rx, other, "!R80 INFO").find("slot=A") != string::npos);
        assert(send(rx, p, "!R80 VERIFY") == "R80 ERR digest\n");
        assert(send(rx, p, "!R80 ACTIVATE") == "R80 ERR verify\n");
        auto bad = data(src);
        bad.back() = 'z';
        assert(send(rx, p, bad) == "R80 ERR crc\n");
        assert(send(rx, p, data(src, sector)) == "R80 ERR offset\n");
        assert(send(rx, p, data(factory.at(base(0)))) == "R80 ERR board\n");
        assert(flash.writes == 0 && rx.restart == Restart::none);
        assert(send(rx, p, data(src)) == "R80 ACK 4096\n");
        assert(send(rx, p, data(src)) == "R80 ERR offset\n");
        assert(banks.choose() == 0 && !banks.read(1).valid(1));
        flash.tear = 123;
        assert(send(rx, p, data(src + sector, sector)) == "R80 ERR flash\n");
        assert(banks.choose() == 0);
        rx.drop(other);
        assert(rx.owner == p);
        rx.drop(p);
        assert(rx.owner == 0);
        assert(send(rx, p, start, UINT32_MAX - 10) == "R80 READY B\n");
        rx.expire(idleMs);
        assert(rx.owner == 0);
        assert(send(rx, p, "!R80 ACTIVATE") == "R80 ERR idle\n");
        auto sendFull = [&](bool damage) {
            assert(send(rx, p, start) == "R80 READY B\n");
            for (unsigned offset = 0; offset < b.length; offset += sector) {
                assert(send(rx, p, data(src + offset, offset)) ==
                       "R80 ACK " + std::to_string(offset + sector) + "\n");
            }
            if (damage)
                flash.mem[base(1) + 8012] ^= 1;
        };
        sendFull(true);
        assert(send(rx, p, "!R80 VERIFY") == "R80 ERR digest\n");
        assert(send(rx, p, "!R80 ABORT") == "R80 ABORTED\n");
        assert(banks.choose() == 0);
        sendFull(false);
        assert(send(rx, p, "!R80 VERIFY").starts_with("R80 VERIFIED "));
        assert(banks.choose() == 0); // even after VERIFY, nothing selects B yet
        flash.mem[base(1) + 8012] ^= 1;
        assert(send(rx, p, "!R80 ACTIVATE") == "R80 ERR verify\n");
        flash.mem[base(1) + 8012] ^= 1;
        auto before = flash;
        flash.tear = 39;
        assert(send(rx, p, "!R80 ACTIVATE") == "R80 ERR publish\n");
        assert(banks.choose() == 0);
        flash = before;
        assert(send(rx, p, "!R80 ACTIVATE") == "R80 ACTIVATE B\n");
        assert(rx.restart == Restart::normal);
        auto published = flash;
        flash.tear = 3;
        assert(banks.choose() == 0 && banks.choose() == 0); // torn trial
        flash = published;
        assert(banks.choose() == 1 && !banks.confirmed(1));
        assert(banks.choose() == 0); // simulated watchdog before health
        flash = published;
        assert(banks.choose() == 1);
        flash.tear = 211;
        assert(!banks.mark(1, 2 * page, healthy));
        assert(banks.choose() == 0);
        flash = published;
        assert(banks.choose() == 1 && banks.mark(1, 2 * page, healthy));
        assert(banks.choose() == 1 && banks.read(1).generation == 2);
        assert(!memcmp(factory.at(0), flash.at(0), meta(0)));
        assert(!memcmp(factory.at(meta(0)), flash.at(meta(0)), sector));
        assert(!memcmp(factory.at(base(0)), flash.at(base(0)), base(1) - base(0)));
        flash.mem[base(1) + 201] ^= 1;
        assert(banks.choose() == 0);
        flash.mem[base(0) + 201] ^= 1;
        assert(banks.choose() == -1); // loader selects BOOTSEL
        std::cout << (p == 1 ? "CDC" : "UART")
                  << " parser, ownership, CRC, SHA, partial sector, interrupted publish, trial, watchdog "
                     "decision, healthy boot and ROM fallback passed\n";
    }
}
uint32_t now() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
int main(int argc, char** argv) {
    assert(argc == 2 || argc == 4);
    Nor flash(argv[1]);
    if (argc == 2) {
        faults(flash);
        return 0;
    }
    Banks<Nor> banks{flash};
    pollfd fd[2] = {{atoi(argv[2]), POLLIN, 0}, {atoi(argv[3]), POLLIN, 0}};
    for (;;) {
        int active = banks.choose();
        assert(active >= 0);
        Server rx{banks, unsigned(active), uid};
        Line lines[2]{};
        auto boot = now();
        BootHealth gate{!banks.confirmed(active), boot, boot};
        while (rx.restart == Restart::none) {
            if (gate.tick(now(), 1000, true) == Health::confirm) {
                assert(banks.mark(active, page * 2, healthy));
                gate.trialBoot = false;
            }
            rx.expire(now());
            assert(poll(fd, 2, 20) >= 0);
            for (unsigned i = 0; i < 2; ++i) {
                if (!(fd[i].revents & POLLIN))
                    continue;
                char buf[251];
                auto n = read(fd[i].fd, buf, sizeof buf);
                assert(n > 0);
                for (int j = 0; j < n; ++j)
                    if (lines[i].push(buf[j], now())) {
                        auto reply = rx.dispatch(i + 1, lines[i], now());
                        lines[i].clear();
                        assert(reply && write(fd[i].fd, reply, strlen(reply)) == ssize_t(strlen(reply)));
                    }
            }
        }
        if (rx.restart == Restart::bootsel)
            break;
    }
    std::ofstream out(argv[1], std::ios::binary);
    out.write(reinterpret_cast<char*>(flash.mem.data()), flash.mem.size());
}
