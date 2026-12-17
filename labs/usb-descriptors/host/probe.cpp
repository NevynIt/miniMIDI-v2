// Direct ALSA. One common frame counter is encoded across lanes using a
// reversible permutation. Every captured word is checked after alignment.
#include <alsa/asoundlib.h>
#include <chrono>
#include <thread>
#include <array>
#include <vector>
#include <deque>
#include <string>
#include <stdexcept>
#include <cstdio>
#include <cstdint>
#include <algorithm>
#include <cstring>

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
long us(Clock::time_point t) {
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - t).count();
}
void check(long rc, const char* msg) {
    if (rc < 0)
        throw std::runtime_error(std::string(msg) + " " + snd_strerror(rc));
}
struct Stream {
    snd_pcm_t* dev = nullptr;
    snd_pcm_uframes_t period, buffer;
    Stream(const char* hw, snd_pcm_stream_t direction, int channels, int period_frames, int periods) {
        check(snd_pcm_open(&dev, hw, direction, SND_PCM_NONBLOCK), "PCM open");
        snd_pcm_hw_params_t* h;
        snd_pcm_hw_params_alloca(&h);
        check(snd_pcm_hw_params_any(dev, h), "PCM parameters");
        check(snd_pcm_hw_params_set_access(dev, h, SND_PCM_ACCESS_RW_INTERLEAVED), "interleave");
        check(snd_pcm_hw_params_set_format(dev, h, SND_PCM_FORMAT_S16_LE), "PCM16");
        check(snd_pcm_hw_params_set_channels(dev, h, channels), "channel count");
        check(snd_pcm_hw_params_set_rate(dev, h, 48000, 0), "rate");
        period = period_frames;
        buffer = period * periods;
        check(snd_pcm_hw_params_set_period_size_near(dev, h, &period, nullptr), "period");
        check(snd_pcm_hw_params_set_buffer_size_near(dev, h, &buffer), "buffer");
        check(snd_pcm_hw_params(dev, h), "hardware params");
        snd_pcm_sw_params_t* sw;
        snd_pcm_sw_params_alloca(&sw);
        check(snd_pcm_sw_params_current(dev, sw), "software params");
        check(snd_pcm_sw_params_set_start_threshold(dev, sw, buffer + 1), "start threshold");
        check(snd_pcm_sw_params(dev, sw), "software params");
        check(snd_pcm_prepare(dev), "prepare");
    }
    ~Stream() {
        if (dev) {
            snd_pcm_drop(dev);
            snd_pcm_close(dev);
        }
    }
};
struct Cable {
    struct Pending {
        uint8_t data[6];
        Clock::time_point sent;
    };
    snd_rawmidi_t *input = nullptr, *output = nullptr;
    long sent = 0, received = 0, worst = 0, sum = 0;
    int pos = 0;
    std::deque<Pending> queue;
    void open(std::string hw, int i) {
        check(snd_rawmidi_open(&input, &output, (hw + "," + std::to_string(i)).c_str(), SND_RAWMIDI_NONBLOCK),
              "RawMIDI open");
        snd_rawmidi_params_t* settings;
        snd_rawmidi_params_alloca(&settings);
        check(snd_rawmidi_params_current(output, settings), "raw params");
        check(snd_rawmidi_params_set_no_active_sensing(output, settings, 1), "raw sensing");
        check(snd_rawmidi_params(output, settings), "raw params");
        // Arm the kernel input substream before any note can return.
        drain();
    }
    ~Cable() {
        if (input)
            snd_rawmidi_close(input);
        if (output)
            snd_rawmidi_close(output);
    }
    void send(int i) {
        // Use the same MIDI channel on all cables to detect cross-talk.
        uint8_t key = uint8_t((sent + 29 * i) % 112 + 8);
        Pending p = {{0x90, key, uint8_t(1 + (sent / 112) % 127), 0x80, key, 0}, Clock::now()};
        auto n = snd_rawmidi_write(output, p.data, 6);
        if (n != 6)
            throw std::runtime_error("MIDI write failed");
        ++sent;
        queue.push_back(p);
    }
    void drain() {
        uint8_t buf[128];
        for (;;) {
            long n = snd_rawmidi_read(input, buf, sizeof buf);
            if (!n || n == -EAGAIN)
                break;
            check(n, "MIDI input");
            for (long i = 0; i < n; ++i) {
                if (queue.empty() || buf[i] != queue.front().data[pos])
                    throw std::runtime_error("Wrong MIDI byte " + std::to_string(buf[i]) + " at " +
                                             std::to_string(pos) + " after " + std::to_string(received) +
                                             " pairs");
                if (++pos == 6) {
                    pos = 0;
                    long delay = us(queue.front().sent);
                    worst = std::max(worst, delay);
                    sum += delay;
                    ++received;
                    queue.pop_front();
                }
            }
        }
        if (!queue.empty() && us(queue.front().sent) > 500000)
            throw std::runtime_error("MIDI echo timeout");
    }
};
static void pattern(int16_t* p, uint32_t id, int channels) {
    uint32_t v = id * 0x9e3779b1u;
    p[0] = int16_t(v);
    p[1] = int16_t(v >> 16);
    for (int i = 2; i < channels; i++) {
        v ^= v << 13;
        v ^= v >> 17;
        v ^= v << 5;
        p[i] = int16_t(v >> 8);
    }
}
int main(int argc, char** argv) try {
    if (argc == 5 && std::string(argv[1]) == "midi") {
        const int midi = atoi(argv[4]);
        if (midi < 1 || midi > 6)
            return 2;
        std::vector<Cable> cables(midi);
        for (int i = 0; i < midi; i++)
            cables[i].open(argv[2], i);
        auto start = Clock::now(), next = start;
        int duration = atoi(argv[3]);
        if (duration < 1 || duration > 7200)
            return 2;
        while (Clock::now() - start < std::chrono::seconds(duration) + 200ms) {
            auto t = Clock::now();
            if (t >= next && t - start < std::chrono::seconds(duration)) {
                for (int i = 0; i < midi; i++)
                    cables[i].send(i);
                next = t + 10ms;
            }
            for (auto& c : cables)
                c.drain();
            std::this_thread::sleep_for(150us);
        }
        for (const auto& c : cables)
            if (c.sent != c.received || !c.received)
                return 1;
        printf("{\"messages_per_cable\":%ld}\n", 2 * cables[0].received);
        return 0;
    }
    if (argc != 7) {
        fprintf(stderr, "probe hw:2,0 seconds channels period periods midi_ports(0..6)\n");
        return 2;
    }
    const int duration = atoi(argv[2]), channels = atoi(argv[3]), period = atoi(argv[4]),
              periods = atoi(argv[5]);
    const int midi = atoi(argv[6]);
    if (duration < 1 || duration > 7200 || (channels != 4 && channels != 2) || period < 48 || period > 4096 ||
        periods < 2 || periods > 64)
        return 2;
    if (midi < 0 || midi > 6)
        return 2;
    std::vector<Cable> cables(midi);
    for (int i = 0; i < midi; i++)
        cables[i].open(argv[1], i);
    Stream record(argv[1], SND_PCM_STREAM_CAPTURE, channels, period, periods);
    Stream play(argv[1], SND_PCM_STREAM_PLAYBACK, channels, period, periods);
    std::vector<int16_t> buf(channels * std::max(record.buffer, play.buffer));
    long written = 0, read = 0, first = -1, errors = 0, matched = 0, stale = 0;
    auto write_audio = [&] {
        long n = snd_pcm_avail_update(play.dev);
        check(n, "playback xrun");
        if (n < long(play.period))
            return;
        if (n > long(play.buffer))
            throw std::runtime_error("playback delay outside buffer");
        for (long j = 0; j < n; j++)
            pattern(&buf[j * channels], written + j + 1, channels);
        auto done = snd_pcm_writei(play.dev, buf.data(), n);
        if (done != -EAGAIN) {
            check(done, "playback");
            written += done;
        }
    };
    write_audio();
    auto start = Clock::now();
    check(snd_pcm_start(record.dev), "capture start");
    check(snd_pcm_start(play.dev), "playback start");
    long trigger = us(start);
    auto next = start;
    auto report = start;
    long last = -1;
    auto emit = [&](bool final) {
        long sent = 0, got = 0, worst = 0, sum = 0;
        for (auto& c : cables) {
            sent += c.sent;
            got += c.received;
            worst = std::max(worst, c.worst);
            sum += c.sum;
        }
        printf("{\"elapsed\":%.3f,\"final\":%s,\"period\":%lu,\"buffer\":%lu,\"trigger_us\":%ld,\"offset\":%"
               "ld,\"checked\":%ld,\"wrong\":%ld,\"stale\":%ld,\"sent\":%ld,\"received\":%ld,\"midi_avg_us\":"
               "%ld,\"midi_max_us\":%ld}\n",
               us(start) * 1e-6, final ? "true" : "false", play.period, play.buffer, trigger, first, matched,
               errors, stale, sent * 2, got * 2, got ? sum / got : 0, worst);
        fflush(stdout);
    };
    while (true) {
        const auto now = Clock::now();
        write_audio();
        long n = snd_pcm_avail_update(record.dev);
        check(n, "capture xrun");
        if (n >= long(record.period)) {
            if (n > long(record.buffer))
                throw std::runtime_error("capture delay outside buffer");
            n = snd_pcm_readi(record.dev, buf.data(), n);
            check(n, "capture");
            if (last < 0)
                last = 0;
            for (int j = 0; j < n; j++, read++) {
                int16_t expected[4];
                pattern(expected, uint32_t(last + 1), channels);
                auto* frame = &buf[j * channels];
                if (first < 0) {
                    if (!std::memcmp(frame, expected, channels * 2))
                        first = read;
                    else if (read > 48000)
                        throw std::runtime_error("No aligned audio return within 1 s");
                    else {
                        for (int col = 0; col < channels; ++col)
                            if (frame[col] != 0) {
                                ++stale;
                                break;
                            }
                        continue;
                    }
                }
                if (std::memcmp(frame, expected, channels * 2))
                    ++errors;
                ++matched;
                ++last;
            }
        }
        if (midi) {
            if (now >= next && now - start < std::chrono::seconds(duration) + 200ms) {
                for (int i = 0; i < midi; i++)
                    cables[i].send(i);
                next = now + 10ms;
            }
            for (auto& c : cables)
                c.drain();
        }
        if (now >= report) {
            emit(false);
            report += 1s;
        }
        if (now - start >= std::chrono::seconds(duration) + 400ms)
            break;
        std::this_thread::sleep_for(150us);
    }
    emit(true);
    for (auto& c : cables)
        if (c.sent != c.received)
            return 1;
    return errors || stale || matched < duration * 48000L;
} catch (const std::exception& e) {
    fprintf(stderr, "%s\n", e.what());
    return 2;
}
