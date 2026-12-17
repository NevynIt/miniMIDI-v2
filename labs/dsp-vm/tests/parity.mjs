import fs from 'node:fs'
import { execFileSync } from 'node:child_process'
import assert from 'node:assert/strict'
import { Machine } from '../web/machine.js'
import { Engine } from '../web/engine.js'
import os from 'node:os'
import path from 'node:path'
const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'vm-'))
try {
  for (const mode of ['FLOAT32', 'FIXED16', 'FIXED32', 'FLOAT64']) {
    const m = await WebAssembly.compile(fs.readFileSync('dist/' + mode + '.wasm'))
    for (const name of fs.readdirSync('examples').filter((x) => x.endsWith('.rack'))) {
      const file = path.join(dir, 'test.dvr')
      const a = new Machine(m, 48000, [fs.readFileSync('examples/' + name, 'utf8')])
      fs.writeFileSync(file, a.image)
      const cli = (...args) => execFileSync('build-' + mode + '/cli', args, { encoding: 'utf8' })
      assert.equal(cli('disasm', file), a.source)
      cli('pack', 'examples/' + name, file)
      const b = new Machine(m, 48000, [fs.readFileSync(file)])
      assert.deepEqual(b.image, a.image, name)
    }
    console.log(mode, 'compiled rack exchange passed')
    const e = new Engine(m),
      f = e.f
    for (const name of fs.readdirSync('examples').filter((x) => x.endsWith('.dsp'))) {
      e.build(fs.readFileSync('examples/' + name, 'utf8'), 48000)
      const file = path.join(dir, 'test.dvm'),
        wav = path.join(dir, 'test.wav')
      fs.writeFileSync(file, e.binary)
      const cli = (...args) => execFileSync('build-' + mode + '/cli', args, { encoding: 'utf8' })
      const { listing } = e.metadata()
      assert.equal(cli('disasm', file), listing)
      cli('assemble', 'examples/' + name, file)
      e.build(fs.readFileSync(file), 48000)
      if (name === 'runaway.dsp') {
        assert.equal(f.render(128, 1, -1), -1)
        continue
      }
      cli('render', file, wav)
      const pcm = fs.readFileSync(wav)
      let max = 0
      for (let pos = 0; pos < 96000; pos += 128) {
        for (let j = 0; j < 128; j++)
          for (let ch = 0; ch < e.ins; ch++)
            e.inputs[ch][j] = 0.5 * Math.sin(((pos + j) * 6.283185307179586 * 220) / 48000)
        assert.equal(f.render(128, pos === 0 ? 1 : pos === 72064 ? 2 : 6, -1), 0)
        for (let j = 0; j < 128; j++)
          for (let ch = 0; ch < e.outs; ch++) {
            const w = e.outputs[ch][j] * 32767
            max = Math.max(max, Math.abs(w - pcm.readInt16LE(44 + 2 * ((pos + j) * e.outs + ch))))
          }
      }
      console.log(mode, name, max.toFixed(5), 'PCM16 counts')
      assert(max <= 1.01)
    }
  }
} finally {
  fs.rmSync(dir, { recursive: true })
}
