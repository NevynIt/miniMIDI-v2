#include "instrument.hpp"
#include <array>
#include <cassert>
#include <cstdio>

int main() {
    using namespace r17;
    Instrument live;
    assert(live.command(Switch) == EmptySlot);
    assert(live.command(Start) == Ok);
    assert(live.command(StageWire) == Ok);
    assert(bank.stage(Glass, 0) == Occupied);
    assert(bank.stage(Glass, 1) == Fixed);
    assert(bank.stage(WireFM, 1, 3) == Short);
    assert(bank.stage(Empty, 1) == Short);
    assert(bank.load(nullptr, 1, 1) == Short);
    assert(bank.select(2) == EmptySlot);
    assert(live.command(Foreign) == Target);
    assert(live.command(BadABI) == ABI);
    assert(bank.active == 0 && live.ready == 1);
    auto original = bank.slots[1];
    Header h;
    std::memcpy(&h, card[WireFM], sizeof h);
    U ptr;
    std::memcpy(&ptr, bank.memory(1) + h.word, 4);
    assert(ptr == B + h.code);
    std::array<uint8_t, Page> snapshot;
    std::memcpy(snapshot.data(), bank.memory(1), Page);
    auto attempt = [&](auto field, U value, Error reason) {
        auto changed = h;
        changed.*field = value;
        std::memcpy(bank.scratch, card[WireFM], Page);
        std::memcpy(bank.scratch, &changed, sizeof changed);
        assert(bank.load(bank.scratch, Page, 1) == reason);
    };
    attempt(&Header::magic, 0, Version);
    attempt(&Header::host, 2, Version);
    attempt(&Header::context, 0, Version);
    attempt(&Header::isa, 6, Target);
    attempt(&Header::needs, 2, Import);
    attempt(&Header::entry, 0, Bounds);
    attempt(&Header::word, UINT32_MAX, Bounds);
    attempt(&Header::word, 3, Bounds);
    attempt(&Header::code, 0, Bounds);
    attempt(&Header::size, UINT32_MAX, Bounds);
    attempt(&Header::size, 4, Bounds);
    attempt(&Header::mode, 9, Bounds);
    attempt(&Header::base, B, Bounds);
    attempt(&Header::check, h.check ^ 1, Integrity);
    for (unsigned i = 0; i < Page; i++) {
        std::memcpy(bank.scratch, card[WireFM], Page);
        bank.scratch[i] ^= 1;
        assert(bank.load(bank.scratch, Page, 1) != Ok);
    }
    // A rechecksummed bad pointer and unapproved code are distinct failures.
    for (unsigned i : {h.word, U(4)}) {
        std::memcpy(bank.scratch, card[WireFM], Page);
        bank.scratch[sizeof h + i] ^= 1;
        const U check = hash(bank.scratch, h.size);
        std::memcpy(bank.scratch + 60, &check, sizeof check);
        assert(bank.load(bank.scratch, Page, 1) == (i == h.word ? Bounds : Unlisted));
    }
    assert(std::memcmp(snapshot.data(), bank.memory(1), Page) == 0);
    assert(bank.slots[1].call == original.call && bank.slots[1].id == original.id && bank.active == 0);
    assert(live.command(StageMist) == Ok);
    std::memcpy(&h, card[Mist], sizeof h);
    assert(!std::memcmp(bank.memory(1), card[Mist] + sizeof h, h.size));
    assert(live.command(Switch) == Ok && bank.active == 1);
    assert(live.command(Switch) == Ok && bank.active == 0);
    live.midi(9, 60, 99);
    int32_t sum[32];
    for (unsigned i = 0; i < 1000; i++) {
        live.block(sum);
        auto phase = live.voice[0].op[0], env = live.voice[0].env;
        assert(phase && env);
        assert(live.command(Switch) == Ok);
        assert(live.voice[0].op[0] == phase && live.voice[0].env == env);
    }
    live.midi(8, 60, 0);
    for (unsigned i = 0; i < 65; i++)
        live.block(sum);
    for (auto x : sum)
        assert(!x);
    std::puts("2048 one-byte corruptions, bad headers, fixups, control/state and 1000 swaps passed");
}
