// Fields are in source order. The guide and the assembly tests use the same examples.
export const declarationGroups = {
  Registers: ['.param', '.state', '.index', '.meter', '.reserve', '.group', '.alias'],
  'Audio and storage': ['.io', '.buffer', '.table', '.shared', '.stream'],
  Ports: ['.in', '.out', '.capacity'],
  'Studio rack': ['@instrument', '@part', '@track', '@route', '@package'],
}

const name = (word, use) => ['name', word, use]
const slot = (reg, use) => ['slot', reg, use + ' Use R0–R63 or auto.']
const bank = (id, use) => ['buffer', id, use + ' Use an unused B0–B7 in this program.']

export const declarations = {
  '.in': {
    title: 'Name a signal input',
    purpose: 'The first named port replaces the default audio layout. Declare only the signals you need.',
    fields: [
      ['type', 'midi', 'Use midi for events or audio for one channel.'],
      name('keys', 'The first MIDI port is number 1. Audio channel numbers start at 0.'),
    ],
    use: 'mcount r0',
    result: 'R0 counts all messages in the input window, including zero on a rest.',
    bad: '.in cc keys',
    fix: 'CC is a message type. Use a MIDI input and filter with each.',
    links: ['decl-out', 'op-mload'],
  },
  '.out': {
    title: 'Publish a signal output',
    purpose: 'Name a MIDI destination or an audio channel, up to eight of each.',
    fields: [
      ['type', 'audio', 'Choose audio or midi.'],
      name('left', 'Use this name in a WRITE or an EMIT for that signal type.'),
    ],
    use: 'write left, 0.25',
    result: 'The first audio lane carries a quarter-scale signal.',
    bad: '.out midi left',
    fix: 'WRITE needs an audio output. Use EMIT for MIDI.',
    links: ['decl-in', 'op-emit'],
  },
  '.capacity': {
    title: 'Size a MIDI window',
    purpose: 'Reserve room for a bounded number of messages before playback.',
    fields: [
      [
        'records',
        '32',
        '1–128 records per direction in use. The default is 64. All output ports share one list.',
      ],
    ],
    use: '.out midi chord\nmroom r0',
    result: 'R0 reports the space still available in the output.',
    bad: '.capacity 0',
    fix: 'Choose at least one record. A program with no MIDI ports reserves no MIDI storage.',
    links: ['op-mroom', 'op-mfailed'],
  },
  '.param': {
    title: 'Give a control a register',
    purpose:
      'A slider or MIDI message sets the value. The patch can read it, but only the control input can change it.',
    fields: [
      name('pitch', 'Use pitch anywhere you would read R12.'),
      slot('r12', 'Holds a fraction from 0 to 1.'),
      ['min', '55', 'Low end of the range, in the chosen unit.'],
      ['max', '880', 'High end. This must be greater than the minimum.'],
      [
        'default',
        '220',
        'Starting value on a fresh VM. It must fall inside the range, including the endpoints.',
      ],
      ['unit', 'hz', 'A unit name for the panel. TUNE reads Hz. DECAY specifically requires t60.'],
      ['cc', '74', 'MIDI controller number 0–127. Use a dash (-) to leave it unmapped.'],
      [
        '[curve]',
        'log',
        'Omit for linear. Log needs positive endpoints. A table ID such as b5 uses at least two values in 0…1 as a custom curve.',
      ],
    ],
    use: 'mul x, pitch\ntune r1, pitch',
    result:
      'At 220 Hz, R12 holds (220 − 55) ÷ (880 − 55) = 0.2. MUL scales X by 0.2. TUNE recovers 220 Hz to calculate R1. The curve changes how the CC reaches that value.',
    bad: '.param pitch r12 0 880 220 hz 74 log',
    fix: 'A logarithmic scale cannot start at zero. Raise the minimum or use linear.',
    links: ['arg-param', 'arg-signal', 'decl-table'],
  },
  '.state': {
    title: 'Remember a signal',
    purpose:
      'Use a persistent register for an envelope, a previous sample or a running estimate. Each voice gets its own copy.',
    fields: [
      name('env', 'A signal you can read and overwrite.'),
      slot('r4', 'Keeps its value between hooks and blocks.'),
      ['initial', '0.5', 'Starting amplitude from −1 to +1. It is set once on a fresh VM.'],
    ],
    use: 'mul env, 0.5',
    result:
      'The first multiply leaves 0.25 in R4. The next one leaves 0.125. X would start again at zero on the next hook.',
    bad: '.state env r4 12',
    fix: '12 is outside the signal range. For a count of 12, use .index and integer instructions.',
    links: ['decl-index', 'decl-meter', 'arg-signal'],
  },
  '.index': {
    title: 'Remember a whole number',
    purpose:
      'Use an index for a buffer cursor, loop counter, seed or oscillator phase. The debugger shows an unsigned integer.',
    fields: [
      name('cursor', 'Use cursor as the word that points at the current cell.'),
      slot('r1', 'Keeps its bits between calls.'),
      ['initial', '3', 'A whole number from 0 to 4,294,967,295.'],
    ],
    use: 'inc cursor\nwrap cursor, 4',
    result:
      'R1 starts at 3. INC takes it to 4 and WRAP returns it to 0. Declaring a cursor does not bind it to a buffer or check its bounds.',
    bad: '.index cursor r1 0.5',
    fix: 'A cursor needs a whole number. For half amplitude, use .state instead.',
    links: ['arg-index', 'arg-word', 'arg-phase', 'decl-state'],
  },
  '.meter': {
    title: 'Publish a signal to the bench',
    purpose:
      'The patch writes a signal and the bench displays the last value. Use it to expose a level without spending an audio output.',
    fields: [
      name('level', 'The caption on the meter and the name in your code.'),
      slot('r15', 'Writable signal. Starts at zero.'),
    ],
    use: 'mov level, x\nabs level',
    result:
      'R15 shows the magnitude of X. A meter does not calculate the peak for you. In sample, the last frame wins unless your code keeps the maximum.',
    bad: '.meter level r15 0',
    fix: 'There is no initial-value field. To set a starting value, write the meter in setup.',
    links: ['decl-param', 'arg-dst', 'op-abs'],
  },
  '.reserve': {
    title: 'Claim adjacent registers',
    purpose:
      'Use one name for the start of a range. This keeps another declaration from taking a slot inside a filter or envelope.',
    fields: [
      name('history', 'Names the first slot. Later names add _1, _2 and so on.'),
      slot('r4', 'The first slot of the range.'),
      [
        'count',
        '4',
        'Claim 1–64 consecutive, unused slots. The last must fit within R63. All start at zero.',
      ],
    ],
    use: 'mov history_2, 0.5',
    result:
      'history, history_1, history_2 and history_3 occupy R4, R5, R6 and R7. This line writes R6. The assembler also accepts the number directly.',
    bad: '.reserve history r61 4',
    fix: 'R61…R64 extends past the bank. Choose R60 or lower, or let auto find a contiguous range.',
    links: ['arg-history', 'arg-coeffs', 'arg-state', 'decl-alias'],
  },
  '.group': {
    title: 'Name a group of registers',
    purpose:
      'The assembler packs a known set of fields into consecutive registers. Each voice gets its own phases and memory.',
    fields: [
      name('bell', 'Names the base. Refer to a field by appending its path, as in bell.op2.level.'),
      slot('auto', 'First free run of enough registers.'),
      [
        'layout',
        'fm6',
        'fm6 needs 21 words, fm2 needs 6, pole needs 2, vca needs 4 and midi needs 9. Every field starts at zero.',
      ],
    ],
    use: 'mov bell.op1.level, 0.4\nnote bell.op1.step, 0.543307\nnative fm5, x, bell',
    result:
      'With an empty bank, the first phase, step and level land in R0, R1 and R2. The call writes X and advances the phases. The first sample of a sine at zero phase is zero.',
    bad: '.group bell r44 fm6',
    fix: '21 words would end at R64. R43 is the last possible start for fm6.',
    links: ['arg-kernel', 'arg-bank', 'op-native', 'decl-index'],
  },
  '.alias': {
    title: 'Give a register another name',
    purpose:
      'The assembler substitutes a register number. An alias allocates nothing, initializes nothing and gives no extra write permission.',
    fields: [
      name('scratch', 'A second spelling for the same slot.'),
      ['register', 'x', 'A physical R0–R63, X, Y or OUT. Use a register token directly.'],
    ],
    use: 'mov scratch, 0.5\nmul x, 0.5',
    result:
      'Both instructions touch X. The result is 0.25 and disappears at the next hook. An alias for R0 would persist, but auto could still allocate R0.',
    bad: '.alias scratch auto',
    fix: 'An alias must point to a specific register. Use .state scratch auto 0 to allocate a new one.',
    links: ['decl-state', 'decl-reserve', 'arg-dst'],
  },
  '.io': {
    title: 'Set the channel counts',
    purpose:
      'Declare the audio connections of one program. Omit this line for a generator with zero inputs and one output.',
    fields: [
      ['inputs', '1', '0–8 input channels. One input exposes IN0 for reading.'],
      [
        'outputs',
        '2',
        '0–8 output channels. Two outputs expose OUT0 and OUT1. They start each block silent.',
      ],
    ],
    use: 'read x, 0\nwrite 0, x\nwrite 1, x',
    result:
      'In sample, this sends one input to both outputs. A channel number selects one frame. A name like IN0 selects the whole block.',
    bad: '.io 1 9',
    fix: 'The upper limit is eight. A control-only program can declare .io 0 0.',
    links: ['arg-channel', 'arg-source', 'arg-buffer', 'decl-part'],
  },
  '.buffer': {
    title: 'Keep a private array',
    purpose:
      'Use this for delay lines and scratch space. Each VM owns a separate zero-filled array that survives block boundaries.',
    fields: [
      name('delay', 'Use delay as the buffer operand or as the base for SEL.'),
      bank('b0', 'Local buffer number.'),
      [
        'length',
        '9600',
        '1–65,536 signal cells, subject to the total per program. The first is 0 and the last is 9599.',
      ],
    ],
    use: 'sel i0, delay\nmov out, 0.5\nstore i0, 0',
    result:
      'This writes 0.5 into the first cell of this voice only. At 48 kHz, a cursor advancing one cell per sample takes 200 ms to go around the array.',
    bad: '.buffer delay b0 0',
    fix: 'An empty buffer cannot be addressed. Allocate at least one cell.',
    links: ['decl-shared', 'decl-stream', 'arg-base', 'arg-index'],
  },
  '.table': {
    title: 'Embed read-only samples',
    purpose: 'Store a waveform or control curve in the program. The number of values sets the length.',
    fields: [
      name('wave', 'A local name for the table.'),
      bank('b1', 'A read-only buffer.'),
      ['values…', '0 1 0 -1', 'One or more signal literals in −1…1. These four occupy cells 0 through 3.'],
    ],
    use: 'sel i0, wave\nlkp_arr i0, 1',
    result:
      'OUT receives the second sample, +1. Use INTERP to read between samples. A CC curve needs two or more nonnegative values, so this bipolar wave cannot serve as one.',
    bad: '.table wave b1 4 0 1 0 -1',
    fix: 'The first 4 would be a sample outside the allowed range. Omit the length and start with the first value.',
    links: ['arg-source', 'arg-phase', 'decl-param', 'op-interp'],
  },
  '.shared': {
    title: 'Connect parts through persistent cells',
    purpose:
      'All parts declaring the same shared number in a rack see the same storage. A value stays there until someone overwrites it.',
    fields: [
      name('notes', 'A local spelling. Another part can call B3 something else.'),
      bank('b3', 'The number connects readers to writers, even across packages.'),
      [
        'length',
        '48',
        'Number of accessible cells from zero. Include the instrument base and three cells per voice. Each program is bounded by its own declaration.',
      ],
    ],
    use: 'sel i0, notes\nslot r2\nlkp_arr i0, r2',
    result:
      'With Keys at base 0, voice 2 gets R2 = 3. OUT receives B3[3], its normalized key. A later reader in the same frame can see an earlier write.',
    bad: '.shared notes b3',
    fix: 'A persistent buffer needs an explicit length. For one block of audio, use .stream on a separate shared number.',
    links: ['decl-instrument', 'decl-stream', 'arg-index', 'op-slot'],
  },
  '.stream': {
    title: 'Share one block of audio',
    purpose:
      'Studio clears the current window at each block boundary, then supplies any routed input. Parts process the same cells in declaration order.',
    fields: [
      name('wet', 'A local name for a writable block.'),
      bank('b1', 'Other parts and @track endpoints connect by number.'),
    ],
    use: 'copy wet, out0\ngain wet, 0.5',
    result:
      'In postblock, copy the completed output into B1 and halve every sample. With 128 frames, the valid indices are 0–127. Use a different bus for persistent data.',
    bad: '.stream wet b1 128',
    fix: 'The running block determines the length. Omit the count. One rack bus cannot be both persistent and streaming.',
    links: ['decl-track', 'decl-shared', 'arg-buffer', 'op-size'],
  },
  '@instrument': {
    title: 'Assign MIDI notes to voices',
    purpose:
      'Declare an instrument before its parts. Each assigned voice publishes three adjacent cells before attack runs.',
    fields: [
      name('Keys', 'Match this name exactly in @part. It is local to the package.'),
      ['voices', '2', '1–16 simultaneous assignments. Each bound part gets one VM per voice.'],
      ['buffer', 'b3', 'Persistent shared bus B0–B7. Use lowercase b in the manifest.'],
      [
        'base',
        '0',
        'First cell. Voice 1 gets 0–2, voice 2 gets 3–5. The full range must fit in 65,536 cells.',
      ],
      [
        'policy',
        'oldest',
        'Both policies prefer free voices, then release tails. With all held, oldest steals the oldest note and drop ignores the new one.',
      ],
      ['channel', '1', 'MIDI channel 1–16 or 0 for all.'],
      ['port', '0', 'Input port 1–255 or 0 for all.'],
      ['[mode]', 'always', 'Optional. Keep processing between notes. Omit to let idle voices sleep.'],
    ],
    use: '@part Sine Keys mix\n.shared notes b3 6',
    result:
      'Both copies of Sine can read the six cells. Each triple holds note ÷ 127, velocity ÷ 127 and gate.',
    bad: '@instrument Keys 2 b3 0 oldest 17 0',
    fix: 'MIDI channels stop at 16. Use 0 to accept every channel.',
    links: ['decl-part', 'decl-shared', 'op-slot'],
  },
  '@part': {
    title: 'Start a program in a rack',
    purpose:
      'The following assembly belongs to this part until the next @ directive or end of file. Part order sets execution order within each phase.',
    fields: [
      name('Pulse', 'The name shown in Studio.'),
      [
        'instrument',
        '-',
        'A previously declared instrument in this package, or a dash for one free-running VM.',
      ],
      [
        'output',
        'mute',
        'Use mix to sum the part into the output. Use mute to run it without adding its output.',
      ],
    ],
    use: '.shared depth b2 1\nblock:\n  sel i0, depth\n  mov out, 0.5\n  store i0, 0\n  ret',
    result: 'Pulse is inaudible by itself. A later part can use B2[0] as a gain control.',
    bad: '@part Pulse - off',
    fix: 'Choose mix or mute. A muted part still executes every block.',
    links: ['decl-instrument', 'decl-shared', 'decl-package'],
  },
  '@track': {
    title: 'Route audio through a stream',
    purpose:
      'Connect a rack audio endpoint to a shared stream. Put track declarations before the parts that process the audio.',
    fields: [
      ['buffer', 'b1', 'The stream number, b0–b7. Declare .stream in each part that accesses it.'],
      ['endpoint', 'out0', 'in0–in7 supply the stream at block start. out0–out7 send it to the rack output.'],
    ],
    use: '@track b1 out1\n@part Paint - mute\n.stream wet b1',
    result:
      'Writing wet now feeds both output channels. Using mute here avoids mixing the part’s own audio a second time.',
    bad: '@track b1 0',
    fix: 'An endpoint includes a direction. Choose in0 or out0.',
    links: ['decl-stream', 'decl-io', 'arg-channel'],
  },
  '@route': {
    title: 'Send a finished MIDI batch',
    purpose:
      'Write this after the parts it connects. The producer runs its full window before the receiver begins.',
    fields: [
      ['source', 'Pulse.beat', 'A free-running part and one of its MIDI output names, joined with a dot.'],
      [
        'destination',
        'Count.bus',
        'Use a later independent part and its MIDI input, or just an instrument name to play its voices.',
      ],
    ],
    use: '@part Pulse - mute\n.out midi beat\n.group m auto midi\nblock:\n  make m, clock, 0\n  emit beat, m\n  ret\n@part Count - mute\n.in midi bus\n.index received auto 0\nblock:\n  mcount received\n  ret\n@route Pulse.beat Count.bus',
    result:
      'Count receives one Clock each block. This illustrates routing. A real MIDI clock needs a tempo source.',
    bad: '@route Count.bus Pulse.beat',
    fix: 'Count.bus is an input. Start with a declared MIDI output in the same package.',
    links: ['decl-part', 'decl-in', 'decl-out', 'op-emit'],
  },
  '@package': {
    title: 'Start a new set of instrument names',
    purpose:
      'This directive stands alone. It ends the preceding part and starts a new package inside the same rack.',
    fields: [],
    use: '@instrument Keys 2 b4 0 drop 1 0\n@part Pad Keys mix',
    result:
      'This package may reuse the name Keys. Its parts must bind to instruments declared here. Shared buffer numbers still connect across packages.',
    bad: '@package Pad',
    fix: '@package takes no name or other fields. Give each instrument and part its own name.',
    links: ['decl-instrument', 'decl-part', 'decl-shared'],
  },
}
export const declarationLine = (key) => [key, ...declarations[key].fields.map((field) => field[1])].join(' ')
