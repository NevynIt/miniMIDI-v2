import { codeOffset } from './bytes.js'

// Each lesson stops on its featured instruction. Run a small block so even
// buffer operations have real inputs and a measurable effect.
export function lesson(engine, entry, phaseBits) {
  const turn = 2 ** phaseBits
  const lines = entry.example
    .replace('{quarter}', turn / 4)
    .replace('{eighth}', turn / 8)
    .split('\n')
  const hook = ['frame', 'read', 'write'].includes(entry.name) ? 'sample:' : 'block:'
  const midi = entry.family === 'MIDI'
  const source = [
    ...(midi ? ['.in midi keys', '.out midi lights', '.group m auto midi'] : ['.io 1 1']),
    ...lines.filter((s) => s.startsWith('.')),
    hook,
  ]
  for (const s of lines.filter((s) => !s.startsWith('.'))) source.push(s.endsWith(':') ? s : '  ' + s)
  if (source.at(-1) !== '  ret') source.push('  ret')
  engine.build(source.join('\n'), 48000)
  const { code } = engine.metadata()
  const pc = code.findLastIndex(({ op }) => op.split(' ')[0] === entry.name)
  const offset = codeOffset(engine.binary, code.length) + 4 * pc
  const { f } = engine
  engine.inputs[0].set([0.5, -0.5, 0.25, 0.125])
  if (midi) f.lessonMidi(0)
  f.start(4, 6)
  f.resume(pc)
  if (pc < 0 || f.pc() !== pc || engine.string(f.fault())) throw Error('Could not reach ' + entry.name)
  const value = (label) => {
    switch (label) {
      case 'Records':
        return f.lessonMidi(1)
      case 'Word0':
        return f.lessonMidi(2)
      case 'Actions':
        return f.lessonMidi(3)
      case 'PC':
        return f.pc()
      case 'Stack':
        return f.depth()
      case 'X':
        return f.value(64)
      case 'OUT':
        return f.value(66)
      case 'I0':
        return f.indirect(0) === 255 ? 'unset' : 'R' + (f.indirect(0) - 128)
      case 'B0[1]':
        return engine.view(0)[1]
      case 'OUT0[0]':
        return engine.view(16)[0]
      default: {
        const id = +label.slice(1)
        if (entry.family === 'Filter') return f.value(id)
        return f.raw(id)
      }
    }
  }
  const watch = () => entry.watch.map(value)
  const before = watch(),
    cost = f.cost()
  return {
    source,
    line: code[pc].line,
    instruction: code[pc].op,
    bytes: engine.binary.slice(offset, offset + 4),
    before,
    step() {
      f.step()
      if (engine.string(f.fault())) throw Error(engine.string(f.fault()))
      return { after: watch(), work: f.cost() - cost }
    },
  }
}
