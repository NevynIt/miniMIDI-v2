#pragma once
// Included with all SMs stopped. Only the dedicated-lane probes (85x)
// route direction commands as driven logic levels. They cannot select D0
// as a shared data pin. Data trials restore all three original opcodes.
namespace marker {
inline bool active(const d0::Setup &s) {
    return s.separate && s.phase == d0::Play && s.id / 10 == 85;
}
inline void reader(const d0::Setup &s, unsigned start, pio_sm_config &cfg) {
    pio0->instr_mem[start + 2] = read39_program_instructions[2];
    if (!active(s))
        return;
    pio0->instr_mem[start + 2] = pio_encode_in(pio_pins, 6);
    sm_config_set_in_shift(&cfg, false, true, 30);
    sm_config_set_wrap(&cfg, start + 2, start + 2);
}
inline void setup(const d0::Setup &s, unsigned start, pio_sm_config &cfg) {
    const bool leader = s.board == d0::A;
    const unsigned emit = leader ? 3 : 22;
    const unsigned shortNumber = continuous::active(s) && continuous::compact(s.id);
    if (!leader) {
#ifdef ALIGNED_PCM
        // PIO0 reads at BCLK high + 4 ticks. Match its WAIT delay.
        pio1->instr_mem[start + 5] = pio_encode_wait_gpio(true, 8) | pio_encode_delay(3);
#endif
        // OUT ISR consumes the zero filler and clears the old receive value.
        pio1->instr_mem[start + 2] = pio_encode_out(pio_isr, 32);
        pio1->instr_mem[start + 4] = pio_encode_set(pio_x, shortNumber ? 15 : 31);
        pio1->instr_mem[start + 16] = pio_encode_set(pio_y, shortNumber ? 29 : 13) | pio_encode_delay(5);
    }
    const auto *code = leader ? guarded_program_instructions : numbered_program_instructions;
    pio1->instr_mem[start + emit] = code[emit];
    pio1->instr_mem[start + emit + 1] = code[emit + 1];
    if (!active(s))
        return;
    // Preserve all delays and branches. Route the second bit of each pair
    // to the output value instead of PINDIRS. Side zero now drives low.
    pio1->instr_mem[start + emit] = pio_encode_out(pio_null, 1);
    pio1->instr_mem[start + emit + 1] = pio_encode_out(pio_pins, 1) | pio_encode_delay(2);
    sm_config_set_sideset(&cfg, 2, true, false);
    sm_config_set_in_pins(&cfg, 9);
}
} // namespace marker
