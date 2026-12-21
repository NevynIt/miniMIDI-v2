#pragma once
// On followers only, use the idle clock-generator space to listen to GP4
// a tick before the main receiver. SM1 and DMA6 have no output function.
namespace early {
alignas(4096) inline uint32_t raw[continuous::Ring][8];
static_assert(sizeof raw == 4096);
struct Observation {
    unsigned checked, mismatches, first, got, want, pc, leftTx, x, y;
};
inline Observation obs;
inline void listen(const d0::Setup &s, unsigned start) {
    obs = {};
    if (s.board == d0::A)
        return;
    for (unsigned i = 0; i < 5; i++)
        pio0->instr_mem[start + i] = read39_program_instructions[i];
    pio0->instr_mem[start + 2] = pio_encode_wait_gpio(true, 8) | pio_encode_delay(2);
    pio0->instr_mem[start + 3] = pio_encode_in(pio_pins, 1);
    auto cfg = read39_program_get_default_config(start);
    sm_config_set_in_pins(&cfg, 4);
    sm_config_set_in_shift(&cfg, false, true, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
    pio_sm_init(pio0, 1, start, &cfg);
    auto d = dma_channel_get_default_config(6);
    channel_config_set_read_increment(&d, false);
    channel_config_set_write_increment(&d, true);
    channel_config_set_ring(&d, true, 12);
    channel_config_set_dreq(&d, pio_get_dreq(pio0, 1, false));
    dma_channel_configure(6, &d, raw, &pio0->rxf[1], continuous::log.frames * 8, true);
}
inline void compare(const d0::Setup &s, unsigned completed) {
    if (s.board == d0::A || completed - obs.checked >= continuous::Ring)
        return;
    for (unsigned f = obs.checked; f < completed; f++) {
        uint32_t got = raw[f % continuous::Ring][0] >> (continuous::compact(s.id) ? 16 : 0);
        auto want = continuous::number(s.id, f);
        if (got != want && !obs.mismatches++) {
            obs.first = f;
            obs.got = got;
            obs.want = want;
        }
        obs.checked = f + 1;
    }
}
// Called only after release() stops all SMs, clears FIFOs and disconnects
// the pins. On a compare failure the parked follower retained X and Y.
inline void inspect() {
    hw_clear_bits(&pio1->sm[0].shiftctrl, PIO_SM0_SHIFTCTRL_FJOIN_TX_BITS);
    auto read = [](auto reg) {
        pio_sm_exec(pio1, 0, pio_encode_mov(pio_isr, reg));
        pio_sm_exec(pio1, 0, pio_encode_push(false, false));
        return pio_sm_get(pio1, 0);
    };
    obs.x = read(pio_x);
    obs.y = read(pio_y);
}
} // namespace early
