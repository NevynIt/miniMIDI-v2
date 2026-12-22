// Desktop only. Each process runs one client, one memory USB controller,
// one TinyUSB stack and one firmware foreground loop. The only interprocess
// message is a completed R120 Wire. Never link this into a panel client.
#include "score.hpp"
static unsigned simulatedOutputs = 0;
static unsigned outputs() {
    return simulatedOutputs;
}
#include "dcd.hpp"
#include <memory>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>

namespace {
using namespace score;
constexpr char role = letter;
static int lane, ppm;
static bool corrupt, ignoreFeedback;
static int phase = 500000;
static unsigned fraction;
void guard() {
    struct stat s {};
    if (lstat("/tmp/minimidi-watch-20261219/STOP", &s) == 0 || errno != ENOENT)
        throw runtime_error("stop");
}
int64_t now() {
    return nowUs;
}

struct Console {
    string stash;
    Console() { setup(0x21, 0x22, 1, 3, 0); }
    ~Console() { setup(0x21, 0x22, 0, 3, 0); }
    void send(const string& s) {
        assert(pending[4].active && s.size() <= pending[4].n);
        memcpy(pending[4].p, s.data(), s.size());
        done(4, s.size());
        service();
    }
    string line() {
        while (pending[132].active) {
            auto p = pending[132];
            if (p.n)
                stash.append(reinterpret_cast<const char*>(p.p), p.n);
            done(132, p.n);
        }
        auto end = stash.find('\n');
        if (end == string::npos)
            return {};
        string result = stash.substr(0, end);
        stash.erase(0, end + 1);
        return result;
    }
    string wait(int) {
        string s = line();
        assert(!s.empty());
        return s;
    }
    string stats() {
        send("stats\n");
        string result;
        for (auto s = wait(0); s != "end"; s = wait(0))
            result += s + '\n';
        return result;
    }
};

struct Midi {
    explicit Midi(const string&) {}
    void send(Msg m) {
        const uint8_t bytes[] = {uint8_t(m.s >> 4), m.s, m.a, m.b};
        assert(pending[5].active && pending[5].n >= 4);
        memcpy(pending[5].p, bytes, 4);
        done(5, 4);
        service();
    }
    void drain(Trace* tr) {
        while (pending[133].active) {
            auto p = pending[133];
            assert(p.n % 4 == 0);
            for (unsigned j = 0; j < p.n; j += 4) {
                assert(p.p[j] == p.p[j + 1] >> 4);
                tr->midi(now(), 'N', p.p[j + 1], p.p[j + 2], p.p[j + 3]);
            }
            done(133, p.n);
        }
    }
};

// Bound both virtual host queues like the requested ALSA configuration.
// DMA on the USB side can use 47, 48 or 49 frames while the client requests 48.
struct Audio {
    static constexpr unsigned long period = 96, buffer = 768;
    static inline Audio *play, *record;
    int16_t pcm[buffer][2]{};
    unsigned rd = 0, wr = 0;
    bool tx, started = false;
    Audio(const string&, bool direction) : tx(direction) {
        (tx ? play : record) = this;
        setup(1, 11, 1, tx ? MM_PLAYBACK : MM_CAPTURE, 0);
    }
    ~Audio() {
        setup(1, 11, 0, tx ? MM_PLAYBACK : MM_CAPTURE, 0);
        (tx ? play : record) = nullptr;
    }
    void start() { started = true; }
    void move(void* data, unsigned n, bool writing) {
        auto* p = static_cast<uint8_t*>(data);
        assert(writing ? n <= buffer - (wr - rd) : n <= wr - rd);
        for (unsigned k = 0; k < n; ++k)
            if (writing)
                memcpy(pcm[wr++ % buffer], p + 4 * k, 4);
            else
                memcpy(p + 4 * k, pcm[rd++ % buffer], 4);
    }
    void io(Trace& t, bool writing) {
        assert(tx == writing);
        unsigned& offset = tx ? t.played : t.captured;
        unsigned n = min({48u, tx ? unsigned(buffer) - (wr - rd) : wr - rd, t.take.capacity() - offset});
        if (n) {
            move((tx ? t.tx : t.rx).data() + 2 * offset, n, tx);
            t.record(now(), tx ? 'W' : 'R', offset, n);
            offset += n;
        }
    }
    static void frame() {
        auto fb = pending[130];
        assert(fb.active && fb.n == 4);
        uint32_t rate;
        memcpy(&rate, fb.p, 4);
        assert(rate >= (47u << 16) && rate <= (49u << 16));
        done(130, 4);
        fraction += ignoreFeedback ? nominal : rate;
        unsigned n = fraction >> 16;
        fraction &= 65535;
        assert(pending[2].active && 4 * n <= pending[2].n);
        play->move(pending[2].p, n, false);
        done(2, n * 4);
        auto p = pending[129];
        assert(p.active && p.n % 4 == 0 && p.n <= 196);
        record->move(p.p, p.n / 4, true);
        done(129, p.n);
    }
};

void idle() {
    guard();
    nowUs += 200;
    if (nowUs % 1000 == 0) {
        if (Audio::play && Audio::play->started) {
            phase += 1000000 + ppm;
            while (phase >= 1000000) {
                phase -= 1000000;
                Audio::frame();
            }
        }
        assert(bus.running());
        unsigned k = bus.timing.blocks;
        auto& outgoing = bus.pipeline[k % Hop];
        static_assert(sizeof(Wire) == 1536);
        if (corrupt && k == 1900)
            reinterpret_cast<unsigned char*>(&outgoing)[100] ^= 1;
        if (::send(lane, &outgoing, sizeof(Wire), MSG_NOSIGNAL) != sizeof(Wire) ||
            ::recv(lane, &bus.incoming, sizeof(Wire), MSG_WAITALL) != sizeof(Wire))
            throw runtime_error("peer stopped");
        bus.completed = true;
    }
    service();
}
#include "perform.hpp"
} // namespace

int main(int argc, char** argv) {
    try {
        guard();
        assert(argc == 8);
        lane = stoi(argv[1]);
        ppm = stoi(argv[6]);
        assert(abs(ppm) <= 300);
        corrupt = string(argv[7]) == "corrupt";
        ignoreFeedback = string(argv[7]) == "fixed";
        Trace tr({role, unsigned(stoul(argv[2])), argv[3], argv[4], argv[5]}, 1430 + role);
        enumerateDevice(role);
        ready = true; // synthetic identity, never asserts physical readiness
        {
            Console cdc;
            simulatedOutputs = string(argv[7]) == "busy" ? 1u << 8 : 0;
            verifyIdle(cdc);
            perform(cdc, tr, "memory");
        }
        if (tr.take.cut()) {
            assert(!port.source.joined);
            while (bus.running())
                idle();
            Console reconnected;
            verifyIdle(reconnected);
            tr.stats = reconnected.stats();
        }
        assert(port.gate.muted() && !port.in.open && !port.out.open);
        tr.save(string(1, role), "PAIRED");
    } catch (const exception& e) {
        fprintf(stderr, "%c hold: %s\n", role, e.what());
        return 1;
    }
}
