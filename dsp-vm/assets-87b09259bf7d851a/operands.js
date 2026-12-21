// Names match the placeholders in the opcode guide. A role can have different
// accepted forms or access modes depending on the instruction.
export const operandGroups = {
  MIDI: ['message', 'kind', 'status', 'midichannel', 'port', 'limit'],
  Values: ['dst', 'signal', 'word', 'param'],
  'Counting and branches': ['bits', 'mask', 'length', 'test', 'label'],
  'Memory and audio': ['indirect', 'base', 'index', 'channel', 'buffer', 'source'],
  'Oscillators and kernels': ['phase', 'step', 'seed', 'key', 'kernel', 'bank'],
  Filters: ['history', 'coeffs', 'q'],
  Envelopes: ['level', 'time', 'residual', 'state', 'gate', 'controls'],
}

const writable = 'A writable R0–R63, X, Y, OUT or a name for one of them.'
const signal = 'A register, a register name or a signal literal from −1 to +1.'
const word = 'A register, a register name or a whole number from 0 to 4,294,967,295.'
const pitch = '.param pitch r12 55 880 220 hz 74 log'
const cutoff = '.param cutoff r12 100 8000 1200 hz 74'
const tail = '.param tail r12 0.05 10 0.72 t60 71 log'
const envelope = `.param rise r12 0 1 0.02 s 73
.param fall r13 0 1 0.06 s 75
.param hold r14 0 1 0.6 ratio 70
.param tail r15 0 2 0.2 s 72`

export const operands = {
  message: {
    title: 'Working message',
    accepts: 'A .group of type midi or its base register.',
    rule: 'Nine consecutive words hold the status, data bytes, length, local input, offset, channel, voice and original status.',
    setup: '.group m auto midi',
    good: 'make m, note_on, 1',
    result: 'The group holds a fresh note on channel 1.',
    bad: 'make r61, note_on, 1',
    fix: 'Reserve all nine registers together with .group m auto midi.',
  },
  kind: {
    title: 'Gesture or message type',
    accepts: 'A numeric class or status family, or a register containing it.',
    rule: 'Use 1 for either note edge, 2 for attack or 3 for release. Channel messages match their high nibble with the low bits cleared.',
    setup: '.group m auto midi\nmake m, note_off, 1',
    good: 'mmatch r12, m, 3',
    result: 'R12 becomes one.',
    bad: 'mmatch r12, m, 0.5',
    fix: 'Use an integer class. The each shorthand also accepts names.',
  },
  status: {
    title: 'Message type',
    accepts: 'A name such as note_on, cc or clock, or a raw status word.',
    rule: 'MAKE sets the length and clears the data bytes. It combines the channel voice status with the requested channel.',
    setup: '.group m auto midi',
    good: 'make m, cc, 1',
    result: 'Set m.cc and m.value before emitting the controller.',
    bad: 'make m, chord, 1',
    fix: 'Build a chord by emitting several note messages.',
  },
  midichannel: {
    title: 'MIDI channel',
    accepts: '1–16 for channel messages. Use zero for system messages.',
    rule: 'This chooses the channel carried in a message. The port is chosen at emission.',
    setup: '.group m auto midi',
    good: 'make m, note_on, 3',
    result: 'The status byte is 146.',
    bad: 'make m, note_on, 2.5',
    fix: 'Use a whole number.',
  },
  port: {
    title: 'Local MIDI output',
    accepts: 'A declared MIDI output, one-based number or register.',
    rule: 'The rack or host connects the output. A register lets the program pick a port while playing.',
    setup: '.out midi chord\n.group m auto midi\nmake m, clock, 0',
    good: 'emit chord, m',
    result: 'Append a one-byte clock.',
    bad: 'emit missing, m',
    fix: 'Declare the destination with .out midi chord.',
  },
  limit: {
    title: 'Exclusive upper bound',
    accepts: 'A raw register or unsigned literal, including a key name.',
    rule: 'ULT compares words as unsigned integers. An equal value returns zero.',
    good: 'ult r0, 59, C4',
    result: '59 is below 60 so R0 becomes one.',
    bad: 'ult r0, 59, -1',
    fix: 'Use a nonnegative limit.',
  },
  dst: {
    title: 'Destination register',
    accepts: writable,
    rule: 'The VM writes the result here. MOV replaces the old value. ADD and MUL read it first. In NATIVE, the destination comes after the kernel name.',
    good: 'mul x, 0.5',
    result: 'X becomes half its previous value. Use R0–R63 to carry a result into the next hook.',
    bad: 'mul 0.8, 0.5',
    fix: 'A literal has nowhere to store the result. Put 0.8 in X with MOV first. A .param is also protected from writes.',
  },
  signal: {
    title: 'Signal value',
    accepts: signal,
    rule: 'The instruction reads an amplitude or multiplier. Fixed16 and Fixed32 use saturating Q1.15 and Q1.31. Floating registers can hold values beyond ±1, but the literal limit still applies.',
    good: 'mul x, 0.2',
    result:
      'X keeps one fifth of its amplitude. A .param source supplies its stored fraction, even if the panel displays Hz.',
    bad: 'mul x, 2',
    fix: 'For twice the amplitude use add x, x. Fixed-point results saturate at the signal limits.',
  },
  word: {
    title: 'Unsigned integer',
    accepts: word,
    rule: 'LIT loads a raw word. IADD, ISUB and IMUL do unsigned arithmetic and wrap at 32 bits. A register source supplies its bits without numeric conversion.',
    good: 'lit r0, 1',
    result:
      'R0 holds the integer one. Compare mov r0, 1, which encodes a full-scale signal. The spelling of the number is the same.',
    bad: 'lit r0, -1',
    fix: 'Negative integer literals are invalid. For all 32 bits set, write 4294967295. For a negative signal, use MOV.',
  },
  param: {
    title: 'Control in its declared units',
    accepts: 'A register declared with .param, addressed by its name or R number.',
    rule: 'TUNE and COEFF recover the physical value from the parameter range. They interpret it as a frequency in Hz. A copy of the fraction in a scratch register has no range information.',
    setup: pitch,
    good: 'tune r1, pitch',
    result:
      'TUNE reads 220 Hz from R12 and writes the phase step into R1. The spelling tune r1, r12 is equivalent.',
    bad: 'tune r1, 220',
    fix: 'Declare the range and default with .param. A bare frequency cannot supply that declaration.',
  },
  bits: {
    title: 'Shift distance',
    accepts: word,
    rule: 'Only the bottom five bits of the count are used. The effective shift is 0–31. Both shifts bring in zeros.',
    good: 'shl r2, 3',
    result: 'If R2 starts at 5, it becomes 40. A distance of 32 would act like zero.',
    bad: 'shl r2, 0.5',
    fix: 'Use a whole number of bit positions. To halve a word use shr r2, 1.',
  },
  mask: {
    title: 'Bits to keep',
    accepts: word,
    rule: 'BAND keeps a destination bit where the mask has a one. Every other bit is cleared.',
    good: 'band r2, 15',
    result:
      '15 is binary 1111. The low four bits survive, so 19 becomes 3. This wraps a nonnegative counter into a 16-cell range.',
    bad: 'band r2, -1',
    fix: 'Use an unsigned mask. For a range whose length is not a power of two, use WRAP with the length.',
  },
  length: {
    title: 'Number of positions',
    accepts: 'A register holding a positive word or an integer literal from 1 to 4,294,967,295.',
    rule: 'WRAP takes the remainder after division by this count. Zero assembles but faults when executed. The count is independent of any selected buffer.',
    good: 'wrap r1, 8',
    result: 'Valid results are 0–7. A cursor at 8 returns to 0 and 11 becomes 3.',
    setup: '.buffer delay b0 8',
    bad: 'wrap r1, delay',
    fix: 'A buffer name does not supply a length. B0 in a numeric context is the note B0. Pass its cell count. For a stream, get the current block length with SIZE.',
  },
  test: {
    title: 'Register to test',
    accepts: 'Any register or register name, including a read-only parameter.',
    rule: 'JZ takes the branch if every bit is zero. JNZ takes it if any bit is set. Both leave the register unchanged.',
    setup: 'lit r2, 4\nloop: dec r2',
    good: 'jnz r2, loop',
    result:
      'With R2 initialized to 4, DEC runs four times. The fourth decrement makes R2 zero and execution continues past JNZ.',
    bad: 'jnz 1, loop',
    fix: 'The test must be a register. JMP takes an unconditional branch.',
  },
  label: {
    title: 'Branch or call target',
    accepts: 'A label in this program. Define it with a trailing colon and refer to it by name.',
    rule: 'A label names the next instruction. It can point forward or backward. The assembler puts the instruction address into the last two bytes, low byte first.',
    setup: 'lit r2, 4\nloop: dec r2',
    good: 'jnz r2, loop',
    result:
      'The branch lands on DEC. The PC counts instructions from zero. Blank lines, comments and declarations take no addresses.',
    bad: 'jnz r2, loop:',
    fix: 'Keep the colon on the definition only. A source line number is not a label either.',
  },
  indirect: {
    title: 'Selector register',
    accepts: 'One of I0–I7. Each holds a selection, separate from the numbered data registers.',
    rule: 'SEL sets the selector. LKP_ARR, STORE, LOOKUP and INTERP reuse it. The choice persists across hooks. Access before the first SEL faults at runtime.',
    setup: '.table wave b1 0 1 0 -1\nsel i0, wave',
    good: 'lkp_arr i0, 1',
    result: 'I0 points to B1. Cell 1 is the second value, so OUT receives +1. I0 still points to B1.',
    bad: 'lkp_arr b1, 1',
    fix: 'Select B1 with SEL first, then pass the selector to LKP_ARR.',
  },
  base: {
    title: 'Start of an address range',
    accepts:
      'A declared buffer, an available IN or OUT channel buffer, or an R0–R63 register. Names work too.',
    rule: 'SEL remembers which array or register starts at index zero. A register base supports LKP_ARR and STORE. Phase-based LOOKUP and INTERP require a buffer.',
    good: 'sel i0, r8',
    result:
      'Now lkp_arr i0, 2 reads R10 into OUT. The largest legal offset is 55, which reaches R63. A STORE into a .param faults.',
    bad: 'sel i0, x',
    fix: 'The temporary registers X, Y and OUT cannot start a register range. Use a numbered register.',
  },
  index: {
    title: 'Zero-based cell offset',
    accepts: word,
    rule: 'The index counts cells from the selected base. LKP_ARR puts the selected value in OUT. STORE copies OUT back to the cell. Neither advances or wraps the index.',
    setup: '.buffer delay b0 8\nsel i0, delay',
    good: 'lkp_arr i0, 7',
    result:
      'This reads the last cell of B0. Index 8 would assemble, then fault at runtime. Use INC and WRAP to move a circular cursor.',
    bad: 'lkp_arr i0, -1',
    fix: 'Negative offsets are invalid. The last index is length minus one.',
  },
  channel: {
    title: 'One input or output channel',
    accepts: 'A literal channel number from 0 to 7, within the count declared by .io for that direction.',
    rule: 'READ uses its second operand to select an input. WRITE uses its first operand to select an output. Both address just the current frame.',
    setup: '.io 1 2\nread x, 0',
    good: 'write 1, x',
    result:
      'The first input sample goes to the second output. OUT is a temporary register. OUT1 is the entire second output buffer.',
    bad: 'write out1, x',
    fix: 'WRITE needs the channel number 1. Use a buffer operation like copy out1, in0 for the entire block.',
  },
  buffer: {
    title: 'Writable destination buffer',
    accepts: 'A declared .buffer, .shared or .stream, or an available OUT0–OUT7. Use its name or buffer ID.',
    rule: 'The operation writes every destination cell. CLEAR and COPY replace data. MIX, GAIN and BIQUAD read and update it. Run these once per block for a whole track.',
    setup: '.io 1 1',
    good: 'copy out0, in0',
    result:
      'Each output frame gets the corresponding input sample. Reversing the arguments would try to write the input.',
    bad: 'copy in0, out0',
    fix: 'Inputs and tables are read-only. Put a writable buffer first.',
  },
  source: {
    title: 'Readable source buffer',
    accepts:
      'Any declared B0–B7, including a table, or an available IN0–IN7 or OUT0–OUT7. Local names work too.',
    rule: 'COPY reads samples. MIX adds them to the destination. Both stop at the destination length. A shorter source faults at runtime.',
    setup: '.io 1 1',
    good: 'mix out0, in0',
    result: 'Adds input channel 0 to the existing output channel 0, one frame at a time.',
    bad: 'mix out0, x',
    fix: 'A single register is not a buffer. Use ADD for two signals, or WRITE to send X to a single frame.',
  },
  phase: {
    title: 'Position within one cycle',
    accepts:
      'SAMPLE needs a register. NEXT and ADV need a writable register. LOOKUP and INTERP accept a register or an unsigned word literal.',
    rule: 'One turn spans 2¹⁶ or 2³² positions, chosen at build time. SAMPLE reads the position. ADV advances it. NEXT reads the sine and then advances. Table reads scale the position across the buffer.',
    setup: pitch + '\ntune r1, pitch',
    good: 'next x, r0, r1',
    result:
      'X receives the sine at R0. R0 advances by R1 and wraps after one turn. Reuse the same phase with SAMPLE before advancing to read it twice.',
    bad: 'next x, 0, r1',
    fix: 'NEXT must write the updated position back. Initialize R0 to zero with .index or LIT and use R0 here.',
  },
  step: {
    title: 'Phase advance per sample',
    accepts: 'NOTE writes a register. NEXT and ADV read an unsigned word literal or a register.',
    rule: 'A step is measured in phase units per frame. NOTE derives it from a normalized MIDI key. TUNE derives it from a frequency parameter.',
    good: 'note r1, 0.543307',
    result:
      'The key rounds to 69, or A4. R1 now holds a step for 440 Hz. Feed that value into next x, r0, r1.',
    bad: 'note 440, 0.543307',
    fix: 'NOTE produces a result, so its first operand needs a writable register. In ADV and NEXT a literal step is legal.',
  },
  seed: {
    title: 'Noise generator state',
    accepts: writable,
    rule: 'NOISE reads and replaces the seed each time. Use a persistent register separate from the destination to get a repeatable sequence.',
    setup: '.index random r1 12345',
    good: 'noise x, random',
    result: 'X gets a noise sample and R1 retains the new seed. A seed of zero starts from one.',
    bad: 'noise x, 12345',
    fix: 'A literal cannot hold the next seed. Set the initial value with .index or LIT.',
  },
  key: {
    title: 'Normalized MIDI note',
    accepts: signal,
    rule: 'NOTE clamps this signal to 0…1, multiplies it by 127 and rounds to the nearest key. An instrument already stores the normalized value in its first voice cell.',
    good: 'note r1, 0.543307',
    result:
      '69 ÷ 127 gives about 0.543307. The VM computes the step for A4. After reading a note cell with LKP_ARR, use note r1, out.',
    bad: 'note r1, 69',
    fix: '69 is a MIDI note number outside the literal signal range. Divide by 127 or read the normalized key from the instrument.',
  },
  kernel: {
    title: 'Compiled operation',
    accepts: 'fm1, fm5, fm32, fm2, pole, vca, drive, fold or ring.',
    rule: 'The assembler resolves the name to a numeric ID. FM replaces the destination. A filter, gain stage or scalar operation processes the sample already there.',
    good: 'native drive, x, 0.5',
    result: 'The drive kernel reads X and writes its result back to X.',
    bad: 'native x, drive, 0.5',
    fix: 'Put the kernel first. A custom assembly routine uses CALL with a label.',
  },
  bank: {
    title: 'Register group or scalar input',
    accepts:
      'Use an fm6 group for fm1, fm5 or fm32. The fm2, pole and vca kernels use a group of the same name. Drive, fold and ring take a signal instead.',
    rule: 'The group name resolves to its first register. Keep the destination outside the group. Field names and types must match the layout.',
    setup: '.group bell auto fm6',
    good: 'native fm5, x, bell',
    result: 'The VM updates the six phases and two feedback registers in bell, then puts the mix in X.',
    bad: 'native fm5, bell.op2.level, bell',
    fix: 'Writing the result into this group would overwrite a field. Write to X or another separate register.',
  },
  history: {
    title: 'Four samples of filter memory',
    accepts: 'The first of four writable numbered registers, R0–R60 or a name for that base.',
    rule: 'FILTER and BIQUAD read and update the previous two inputs and previous two outputs in order. Each independent channel needs its own history.',
    setup: cutoff + '\n.reserve hist r4 4\n.reserve taps r20 5\ncoeff taps, cutoff, 0.707',
    good: 'filter x, hist, taps',
    result:
      'R4–R7 remember the filter state. R20–R24 hold coefficients prepared by COEFF. Keep the two ranges separate.',
    bad: 'filter x, r61, taps',
    fix: 'Four slots starting at R61 would run past R63. Choose a lower base.',
  },
  coeffs: {
    title: 'Five filter coefficients',
    accepts: 'The start of five consecutive numbered registers, R0–R59 or its name.',
    rule: 'COEFF writes all five slots. FILTER and BIQUAD read them. Share one set across channels with the same cutoff and Q, while keeping separate histories.',
    setup: cutoff,
    good: 'coeff r20, cutoff, 0.707',
    result:
      'R20–R24 hold the three feedforward and two feedback coefficients. A .reserve range keeps other declarations out.',
    bad: 'coeff r60, cutoff, 0.707',
    fix: 'Five coefficients would reach R64. R59 is the highest valid starting register.',
  },
  q: {
    title: 'Filter resonance',
    accepts: signal,
    rule: 'Q controls the emphasis around the cutoff. COEFF reads the raw signal value and clamps it to 0.1…20. A .param in this position supplies its stored fraction.',
    setup: cutoff,
    good: 'coeff r20, cutoff, 0.707',
    result: 'A Q near 0.707 gives a smooth low-pass response. Higher values emphasize the cutoff more.',
    bad: 'coeff r20, cutoff, 2',
    fix: 'Q is a signal operand, so even a floating-point build limits literals to ±1. A floating register can supply a larger signal.',
  },
  level: {
    title: 'Current envelope amplitude',
    accepts: writable,
    rule: 'DECAY reads the amplitude and stores a smaller value in the same slot. A negative level faults at runtime. Keep it in a persistent register to accumulate the decay.',
    setup: tail + '\n.state env r4 1',
    good: 'decay env, tail, r5',
    result:
      'Each sample reduces R4. With the default time, after about 0.72 seconds the level is roughly one thousandth of its start, subject to rounding.',
    bad: 'decay 1, tail, r5',
    fix: 'The changing amplitude must live in a register. Set its starting value before the first DECAY.',
  },
  time: {
    title: 'Time to decay by 60 dB',
    accepts: 'A .param with unit t60 and a range contained in 0.05–60 seconds.',
    rule: 'DECAY reads this time in seconds. The DSP derives a per-sample factor at the current sample rate. A logarithmic CC curve gives finer control over short times.',
    setup: tail + '\n.state level r4 1',
    good: 'decay r4, tail, r5',
    result:
      'The default sets a 720 ms decay time. The amplitude lives in R4 and the rounding residual lives in R5.',
    bad: 'decay r4, 0.72, r5',
    fix: 'Use a declared t60 control. A literal or a .param with unit s cannot be used here.',
  },
  residual: {
    title: 'Carry small rounding losses',
    accepts: 'A separate writable register, distinct from both other operands.',
    rule: 'Fixed-point MULCARRY and DECAY carry discarded bits into the next update. Start at zero and dedicate one persistent slot per calculation. Floating builds clear it.',
    good: 'mulcarry r4, 0.99, r5',
    result:
      'R4 holds the scaled signal and R5 remembers the remainder. Reuse R5 on the next sample of this same envelope.',
    bad: 'mulcarry r4, 0.99, r4',
    fix: 'Using R4 for both the amplitude and the remainder would overwrite the result. Use a separate slot.',
  },
  state: {
    title: 'Four words of ADSR memory',
    accepts: 'The first of four consecutive writable registers, R0–R60 or a name for that base.',
    rule: 'ADSR reads and updates the level, stage, elapsed samples and starting level. The stage goes from 0 idle through 1 attack, 2 decay, 3 sustain and 4 release.',
    setup: envelope,
    good: 'adsr r4, out, rise',
    result:
      'R4 is the amplitude to multiply into the audio. R5 is the stage to test before DONE. R6 and R7 track progress.',
    bad: 'adsr r10, out, rise',
    fix: 'R10–R13 would overwrite the controls at R12 and R13. Choose four slots outside the control range.',
  },
  gate: {
    title: 'Hold or release an envelope',
    accepts: signal,
    rule: 'A positive value opens the gate. Zero or a negative value closes it. An instrument writes the gate two cells after the voice base. Read it again on every frame.',
    setup: envelope,
    good: 'adsr r4, out, rise',
    result:
      'After LKP_ARR reads the gate into OUT, ADSR follows it. A falling gate starts release from the current level.',
    bad: 'adsr r4, 127, rise',
    fix: 'Use 1 for an open gate, 0 for a closed one, or a register such as OUT for a changing gate.',
  },
  controls: {
    title: 'Four ADSR parameters',
    accepts: 'The first of four consecutive .param registers, starting at R0–R60.',
    rule: 'Order matters. Attack, decay and release each span 0–60 seconds. Sustain, in the third slot, is a level from 0 to 1. All four ranges must fit those limits.',
    setup: envelope,
    good: 'adsr r4, out, rise',
    result:
      'R12–R15 provide 20 ms attack, 60 ms decay, 60% sustain and 200 ms release. Only the first name appears in the instruction.',
    bad: 'adsr r4, out, fall',
    fix: 'Starting at R13 would skip attack and include undeclared R16. Pass the first parameter in the group.',
  },
}
