#include "dcd.hpp"
int main(int argc, char** argv) {
    assert(argc == 2);
    Role role = argv[1][0] == 'A' ? Role::A : Role::C;
    enumerateDevice(argv[1][0]);
    for (unsigned pass = 1; pass <= 2; pass++) {
        setup(0x21, 0x22, 1, 3, 0);
        assert(tud_cdc_connected());
        const char cmd[] = "id\n";
        memcpy(pending[4].p, cmd, 3);
        done(4, 3);
        char read[4]{};
        assert(tud_cdc_read(read, 3) == 3 && !strcmp(read, cmd));
        assert(port.start(role, pass, Matrix::Straight));
        BridgePort far;
        assert(far.start(other(role), pass, Matrix::Straight));
        port.source.join(0);
        far.source.join(0);
        const uint8_t m[4] = {9, 144, 62, 47};
        memcpy(pending[5].p, m, 4);
        done(5, 4);
        receiveMidi(20);
        transmitMidi();
        assert(!pending[133].active); // no local echo
        Wire w{};
        Stereo pcm{};
        port.encode(0, w, pcm);
        assert(far.decode(0, &w, pcm) && far.dest.count == 1 && far.dest.pending[0].b == 47);
        assert(far.source.push(far.here, 0, 144, 62, 101));
        far.encode(0, w, pcm);
        assert(port.decode(0, &w, pcm));
        transmitMidi();
        assert(pending[133].active && pending[133].n == 4 && pending[133].p[3] == 101);
        done(133, 4);
        setup(1, 11, 1, 1, 0);
        setup(1, 11, 1, 2, 0);
        assert(port.in.open && port.out.open);
        streaming = true;
        unsigned request = nominal, sent = 0, recv = 0, play = 0, primed = 0;
        for (unsigned j = 0; j < 800; j++) {
            auto& fb = pending[130];
            assert(fb.active && fb.n == 4);
            uint32_t val;
            memcpy(&val, fb.p, 4);
            assert(val >= (47 << 16) && val <= (49 << 16));
            request = val;
            done(130, 4);
            auto& out = pending[2];
            assert(out.active && out.n == 196);
            int16_t block[98];
            const unsigned n = j % 3 + 47;
            for (unsigned k = 0; k < n; k++) {
                block[k * 2] = int16_t(400 + sent % 2000);
                block[k * 2 + 1] = -block[k * 2];
                ++sent;
            }
            memcpy(out.p, block, n * 4);
            done(2, n * 4);
            port.out.playback(pcm);
            if (port.out.primed)
                for (unsigned k = 0; k < 48; ++k) {
                    assert(pcm.pcm[2 * k] == 400 + int(play % 2000) && pcm.pcm[2 * k + 1] == -pcm.pcm[2 * k]);
                    ++play;
                }
            // Distinct *far* wire source. Never loop playback into capture.
            for (unsigned k = 0; k < 48; ++k) {
                pcm.pcm[k * 2] = int16_t(10000 + (j * 48 + k) % 4000);
                pcm.pcm[k * 2 + 1] = -pcm.pcm[k * 2];
            }
            far.encode(j + 1, w, pcm);
            assert(port.decode(j + 1, &w, pcm));
            port.in.record(pcm);
            auto& in = pending[129];
            assert(in.active && in.n <= 196 && in.n % 4 == 0);
            memcpy(block, in.p, in.n);
            for (unsigned k = 0; k < in.n / 4; ++k) {
                if (!recv && !block[2 * k]) {
                    ++primed;
                    continue;
                }
                assert(block[2 * k] == 10000 + int(recv % 4000) && block[2 * k + 1] == -block[2 * k]);
                ++recv;
            }
            done(129, in.n);
        }
        assert(play > 38000 && recv > 38000 && !writeFault && !malformed && !port.in.faults &&
               !port.out.faults);
        assert(request != nominal);
        setup(0x21, 0x22, 0, 3, 0);
        assert(!port.source.joined && !port.out.fifo.size && !port.in.fifo.size);
        setup(1, 11, 0, 1, 0);
        setup(1, 11, 0, 2, 0);
        assert(!port.in.open && !port.out.open);
        pending[129] = pending[130] = pending[2] = {}; // discard in-flight ISO on endpoint teardown
        port.stop();
        printf("TinyUSB %s pass %u: CDC, MIDI opposite D4, UAC2 OUT %u IN %u frames checked, %u prime "
               "frames, feedback %u, alt0 and DTR release OK\n",
               argv[1], pass, play, recv, primed, request);
    }

    // Real commands through the pinned CDC class and our foreground loop.
    setup(0x21, 0x22, 1, 3, 0);
    auto cdc = [](std::string text) {
        if (!text.empty()) {
            assert(pending[4].active && text.size() <= pending[4].n);
            memcpy(pending[4].p, text.data(), text.size());
            done(4, text.size());
        }
        service();
        std::string result;
        while (pending[132].active) {
            const auto sent = pending[132];
            if (sent.n)
                result.append(reinterpret_cast<char*>(sent.p), sent.n);
            done(132, sent.n);
        }
        return result;
    };
    assert(cdc("arm 3 16 0\n") == "ERR idle\n");
    ready = true;
    assert(cdc("ID\r\n").find("ready=1 busy=0") != std::string::npos);
    assert(cdc("arm 3 16 8\n") == "ERR arm\n");
    assert(cdc("arm 3 16 1\n") == "OK arm\nGO\n");
    assert(cdc("PANIC\n") == "OK stopped\n" && port.gate.muted());
    assert(cdc("arm 3 16 0\n") == "ERR stale\n");
    assert(cdc("arm 4 800 2\n") == "OK arm\nGO\n");
    for (int k = 1; k < 799; k++) {
        assert(cdc(k == 752 ? "tick\n" : "").empty());
        if (k == 755)
            assert(!port.source.joined);
    }
    assert(cdc("") == "DONE\n" && !bus.running() && port.gate.muted());
    const auto report = cdc("stats\n");
    assert(report.find("state=2 blocks=800 total=800 good=800 bad=0") != std::string::npos);
    assert(report.substr(report.size() - 4) == "end\n");
    assert(cdc("arm 5 800 4\n") == "OK arm\nGO\n");
    for (int k = 1; k < 799; k++) {
        assert(cdc(k % 125 ? "" : "tick\n").empty());
        assert(port.source.joined);
    }
    assert(cdc("") == "DONE\n" && port.gate.muted());
    printf("CDC %s readiness, invalid matrix, Panic, stale arm, expiry, fresh arm, 125 ms heartbeats and "
           "full stats OK\n",
           argv[1]);
}
