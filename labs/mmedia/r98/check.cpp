// Run from the generated directory. Compare every signed frame and exercise
// the pinned Live panel in its eight-drum layout.
#include "embedded.hpp"
#include "mmb1.hpp"
#include "panel.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

using namespace mmb1;
using Bytes = std::vector<uint8_t>;
static Bytes read(const std::string &path) {
    std::ifstream file(path, std::ios::binary);
    assert(file.good());
    return {std::istreambuf_iterator<char>(file), {}};
}

static void check_pcm(const Bank &bank, const std::string &kind, unsigned count) {
    const char *names[] = {"kick", "snare", "hat",   "rim",  "tom",
                           "bell", "wood",  "crash", "Reed", "Halo"};
    for (unsigned id = 0; id < count; ++id) {
        const auto *s = bank.find(id);
        const auto path = "pcm/" + kind + "/" + std::to_string(id) + "-" + names[id];
        const auto raw = read(path + ".s16le"), doubled = read(path + "-48k.s16le");
        assert(s && s->root == (id < 8 ? 36 + id : id == reed ? 60 : 72));
        assert(s->frames * 2 == raw.size() && doubled.size() == 2 * raw.size());
        assert(s->at(0) == 0 && s->at(s->frames - 1) == 0 && s->at(s->frames) == 0);
        for (unsigned i = 0; i < s->frames; ++i) {
            const int a = s->at(i), b = s->at(i + 1);
            assert(uint16_t(a) == le16(raw.data() + i * 2));
            assert(uint16_t(a) == le16(doubled.data() + i * 4));
            assert(uint16_t((a + b) / 2) == le16(doubled.data() + i * 4 + 2));
        }
    }
    assert(!bank.find(count) && !bank.find(UINT32_MAX));
}

static void pads(const Bank &sd, const Bank &flash) {
    static live::Panel panel;
    apc::map::Drums drums;
    const unsigned pitch[] = {74, 198, 3080, 730, 139, 371, 1040, 1860};
    for (int kit = 0; kit < 8; ++kit) {
        for (int key = 0; key < 128; ++key) {
            const int sound = live::drumSound(kit, key);
            const int id = sound % 8;
            assert(id == live::factoryRoles.role(kit, key));
            assert(sd.find(id) && flash.find(id));
            assert(drums.hit(sound / 8, id, 127));
            assert(drums.voices[id].step == pitch[id] * tuning_q7[sound / 8] * 699u);
        }
    }
    const int velocity[] = {32, 64, 96, 127};
    for (int id = 0; id < 8; ++id) {
        const int bottom = 16 + id / 4 * 16 + id % 4 * 2;
        for (const Bank *bank : {&sd, &flash}) {
            int last = 0;
            for (int step = 0; step < 4; ++step) {
                const auto hit = panel.hit(bottom + step % 2 - step / 2 * 8);
                assert(hit.index == id && hit.velocity == velocity[step]);
                const auto *s = bank->find(id);
                int peak = 0;
                for (unsigned j = 0; j < s->frames; ++j)
                    peak = std::max(peak, std::abs(s->at(j) * hit.velocity / 127));
                assert(peak > last && peak < 32767);
                last = peak;
            }
        }
    }
}

int main() {
    const auto full = read("stage/BANK.BIN"), tiny = read("flash/BANK.BIN");
    assert(crc32(reinterpret_cast<const uint8_t *>("123456789"), 9) == 0xcbf43926u);
    assert(sizeof(embedded) == tiny.size() && std::equal(tiny.begin(), tiny.end(), embedded));
    Bank sd{}, flash{};
    assert(decode(embedded, sizeof(embedded), flash) == Error::ok);
    // Deliberately displace the base, even file offsets still decode safely.
    Bytes storage(1);
    storage.insert(storage.end(), full.begin(), full.end());
    assert(decode(storage.data() + 1, full.size(), sd) == Error::ok);
    check_pcm(sd, "sd", 10);
    check_pcm(flash, "flash", 9);
    pads(sd, flash);

    Bank live = flash;
    assert(decode(nullptr, 16, live) == Error::size);
    for (size_t n = 0; n < full.size(); ++n)
        assert(decode(full.data(), n, live) == Error::size);
    Bytes large(sd_limit + 1);
    assert(decode(large.data(), large.size(), live) == Error::size);
    int rejected = 0;
    for (const auto &f : std::filesystem::directory_iterator("cases")) {
        if (f.path().filename() == "valid.bin")
            continue;
        const auto damaged = read(f.path().string());
        assert(decode(damaged.data(), damaged.size(), live) != Error::ok);
        ++rejected;
        for (unsigned id = 0; id < 9; ++id)
            assert(live.find(id)->pcm == flash.find(id)->pcm);
        assert(!live.find(halo));
    }
    const auto good = read("cases/valid.bin");
    assert(decode(good.data(), good.size(), live) == Error::ok);
    assert(!live.find(1) && live.find(0)->at(0) == 4660);
    assert(live.find(8)->at(0) == -32768 && live.find(8)->at(4) == 32767);
    std::cout << "Native · 19 PCM pairs, all 1024 Live kit/key combinations, 2 × 32 pad peaks, "
              << rejected << " rejected files, " << full.size() << " truncations\n";
}
