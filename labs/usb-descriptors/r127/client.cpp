// One role per process. No network, other client, synthesis or through port.
// ALSA setup adapted from host/probe.cpp. Abort on xrun instead of hiding it.
#include "score.hpp"
#include <alsa/asoundlib.h>
#include <chrono>
#include <csignal>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
#include <memory>
#include <random>

namespace {
using namespace score;
using Clock = chrono::steady_clock;
constexpr char role = R127_CLIENT;
constexpr const char* stopFlag = "/tmp/minimidi-watch-20261219/STOP";
volatile sig_atomic_t interrupt = 0;
void interrupted(int) {
    interrupt = 1;
}
void guard() {
    struct stat s {};
    if (interrupt || lstat(stopFlag, &s) == 0 || errno != ENOENT)
        throw runtime_error("stop");
}
int64_t now() {
    return chrono::duration_cast<chrono::microseconds>(Clock::now().time_since_epoch()).count();
}
void check(long rc, const char* op) {
    if (rc < 0)
        throw runtime_error(string(op) + " " + snd_strerror(int(rc)));
}
struct Console {
    int fd;
    string stash;
    explicit Console(const string& node) {
        fd = ::open(node.c_str(), O_RDWR | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);
        termios term{};
        if (fd < 0 || ioctl(fd, TIOCEXCL) < 0 || tcgetattr(fd, &term) < 0)
            throw runtime_error("exclusive CDC unavailable");
        cfmakeraw(&term);
        cfsetspeed(&term, B115200);
        term.c_cflag |= CLOCAL | CREAD | HUPCL;
        int dtr = TIOCM_DTR;
        if (tcsetattr(fd, TCSANOW, &term) < 0 || tcflush(fd, TCIOFLUSH) < 0 || ioctl(fd, TIOCMBIS, &dtr) < 0)
            throw runtime_error("CDC setup");
        usleep(20000);
    }
    void send(const string& cmd) {
        if (write(fd, cmd.data(), cmd.size()) != ssize_t(cmd.size()))
            throw runtime_error("CDC send");
    }
    string line() {
        char b[512];
        ssize_t n = read(fd, b, sizeof b);
        if (n > 0)
            stash.append(b, n);
        if (n < 0 && errno != EAGAIN && errno != EINTR)
            throw runtime_error("CDC read");
        if (stash.size() > 4096)
            throw runtime_error("CDC framing");
        auto e = stash.find('\n');
        if (e == string::npos)
            return {};
        auto s = stash.substr(0, e);
        stash.erase(0, e + 1);
        return s;
    }
    string wait(int ms) {
        auto until = now() + ms * 1000;
        while (now() < until) {
            guard();
            auto s = line();
            if (!s.empty())
                return s;
            usleep(500);
        }
        throw runtime_error("CDC timeout");
    }
    string stats() {
        send("stats\n");
        string result;
        for (int i = 0; i < 8; i++) {
            auto s = wait(500);
            if (s == "end")
                return result;
            if (s != "DONE")
                result += s + '\n';
        }
        throw runtime_error("stats incomplete");
    }
    ~Console() { close(fd); }
};
struct Audio {
    snd_pcm_t* dev = nullptr;
    unsigned long period = 96, buffer = 768;
    Audio(const string& name, snd_pcm_stream_t direction) {
        check(snd_pcm_open(&dev, name.c_str(), direction, SND_PCM_NONBLOCK), "PCM");
        snd_pcm_hw_params_t* h;
        snd_pcm_hw_params_alloca(&h);
        check(snd_pcm_hw_params_any(dev, h), "parameters");
        check(snd_pcm_hw_params_set_access(dev, h, SND_PCM_ACCESS_RW_INTERLEAVED), "interleave");
        check(snd_pcm_hw_params_set_format(dev, h, SND_PCM_FORMAT_S16_LE), "PCM16");
        check(snd_pcm_hw_params_set_channels(dev, h, 2), "stereo");
        check(snd_pcm_hw_params_set_rate(dev, h, 48000, 0), "rate");
        check(snd_pcm_hw_params_set_period_size_near(dev, h, &period, nullptr), "period");
        check(snd_pcm_hw_params_set_buffer_size_near(dev, h, &buffer), "buffer");
        check(snd_pcm_hw_params(dev, h), "apply");
        if (buffer < 192 || buffer > 4096)
            throw runtime_error("unexpected ALSA buffering");
        snd_pcm_sw_params_t* sw;
        snd_pcm_sw_params_alloca(&sw);
        check(snd_pcm_sw_params_current(dev, sw), "software");
        check(snd_pcm_sw_params_set_start_threshold(dev, sw, buffer + 1), "threshold");
        check(snd_pcm_sw_params(dev, sw), "apply");
        check(snd_pcm_prepare(dev), "prepare");
    }
    void io(Trace& tr, bool tx) {
        auto& at = tx ? tr.played : tr.captured;
        auto& samples = tx ? tr.tx : tr.rx;
        if (at >= tr.take.capacity())
            return;
        auto* ptr = &samples[2 * at];
        unsigned count = min(48u, tr.take.capacity() - at);
        auto n = tx ? snd_pcm_writei(dev, ptr, count) : snd_pcm_readi(dev, ptr, count);
        if (n == -EAGAIN || n == 0)
            return;
        check(n, "PCM transfer");
        tr.record(now(), tx ? 'W' : 'R', at, n);
        at += unsigned(n);
    }
    ~Audio() {
        if (dev) {
            snd_pcm_drop(dev);
            snd_pcm_close(dev);
        }
    }
};
struct Midi {
    snd_rawmidi_t *in = nullptr, *out = nullptr;
    uint8_t status = 0, a = 0;
    bool first = true;
    explicit Midi(const string& hw) {
        check(snd_rawmidi_open(&in, &out, (hw + ",0").c_str(), SND_RAWMIDI_NONBLOCK), "RawMIDI");
        snd_rawmidi_params_t* params;
        snd_rawmidi_params_alloca(&params);
        check(snd_rawmidi_params_current(out, params), "raw settings");
        check(snd_rawmidi_params_set_no_active_sensing(out, params, 1), "sensing");
        check(snd_rawmidi_params(out, params), "raw apply");
        drain(nullptr);
    }
    void send(Msg m) {
        const uint8_t b[] = {m.s, m.a, m.b};
        if (snd_rawmidi_write(out, b, 3) != 3)
            throw runtime_error("short MIDI write");
    }
    void drain(Trace* trace) {
        uint8_t b[256];
        for (int budget = 0; budget < 4; budget++) {
            auto n = snd_rawmidi_read(in, b, sizeof b);
            if (n == -EAGAIN || n == 0)
                return;
            check(n, "RawMIDI input");
            if (!trace)
                continue;
            for (int j = 0; j < n; j++) {
                if (b[j] & 128) {
                    status = b[j];
                    first = true;
                    if (status != 144 && status != 128 && status != 176)
                        throw runtime_error("unexpected RawMIDI");
                } else if (!status)
                    throw runtime_error("missing status");
                else if (first) {
                    a = b[j];
                    first = false;
                } else {
                    trace->midi(now(), 'N', status, a, b[j]);
                    first = true;
                }
            }
        }
        throw runtime_error("unexpected RawMIDI burst");
    }
    ~Midi() {
        if (out)
            snd_rawmidi_close(out);
        if (in)
            snd_rawmidi_close(in);
    }
};

void perform(Console& cdc, Trace& tr, const string& hw) {
    Midi midi(hw);
    unique_ptr<Audio> tx, rx;
    if (tr.take.audio()) {
        tx = make_unique<Audio>(hw, SND_PCM_STREAM_PLAYBACK);
        rx = make_unique<Audio>(hw, SND_PCM_STREAM_CAPTURE);
        fprintf(stderr, "%c PCM TX period/buffer %lu/%lu RX %lu/%lu\n", role, tx->period, tx->buffer,
                rx->period, rx->buffer);
    }
    auto& t = tr.take;
    guard();
    cdc.send("arm " + to_string(t.run) + " " + to_string(t.duration()) + " " + to_string(mode(t.matrix)) +
             "\n");
    if (cdc.wait(500) != "OK arm")
        throw runtime_error("arm refused");
    fprintf(stderr, "%c armed\n", role);
    puts("ARMED");
    fflush(stdout);
    int64_t tick = 0, deadline = now() + 15500000, start = 0;
    for (;;) {
        guard();
        auto time = now();
        if (time > deadline)
            throw runtime_error("no clock or no completion");
        if (time >= tick) {
            cdc.send("tick\n");
            tick = time + 125000;
        }
        auto s = cdc.line();
        if (s == "GO" && !start) {
            start = now();
            deadline = start + (t.duration() + 1000) * 1000LL;
            if (rx) {
                for (unsigned q = 0; q < tx->buffer / 48 + 1; q++)
                    tx->io(tr, true);
                check(snd_pcm_start(rx->dev), "capture start");
                check(snd_pcm_start(tx->dev), "playback start");
            }
        } else if (s == "DONE") {
            if (!start || time - start < (t.duration() - 200) * 1000LL)
                throw runtime_error("early stop");
            midi.drain(&tr);
            break;
        } else if (!s.empty())
            throw runtime_error("unexpected control " + s);
        if (start) {
            auto elapsed = now() - start;
            if (t.cut() && elapsed >= Cut * 1000)
                return; // close while held, no explicit off
            tr.due(elapsed, [&](Msg m) {
                const auto before = now();
                midi.send(m);
                return before;
            });
            midi.drain(&tr);
            if (rx)
                for (int j = 0; j < 4; ++j) {
                    tx->io(tr, true);
                    rx->io(tr, false);
                }
        }
        usleep(200);
    }
    tx.reset();
    rx.reset();
    tr.stats = cdc.stats();
    fprintf(stderr, "%s", tr.stats.c_str());
}
} // namespace
int main(int argc, char** argv) {
    try {
        signal(SIGINT, interrupted);
        signal(SIGTERM, interrupted);
        if (argc != 9 || string(argv[1]) != "--verified-native")
            throw runtime_error("use take.py");
        guard();
        const string card = argv[3];
        if (card.empty() || card.find_first_not_of("0123456789") != string::npos)
            throw runtime_error("card");
        Console cdc(argv[2]);
        cdc.send("id\n");
        auto id = cdc.wait(750);
        if (id.find(string("R127 ") + role + " ready=1 busy=0 run=") != 0)
            throw runtime_error("role or readiness mismatch");
        if (string(argv[4]) == "stats") {
            printf("%s", cdc.stats().c_str());
            return 0;
        }
        Trace trace({role, unsigned(stoul(argv[4])), argv[5], argv[6], argv[7]}, random_device{}());
        try {
            perform(cdc, trace, "hw:" + card + ",0");
        } catch (...) {
            try {
                cdc.send("panic\n");
            } catch (...) {
            }
            trace.save(string(argv[8]) + "-partial", "INCOMPLETE");
            throw;
        }
        trace.save(argv[8], "NATIVE");
    } catch (const exception& e) {
        fprintf(stderr, "%c hold: %s\n", role, e.what());
        return 1;
    }
}
