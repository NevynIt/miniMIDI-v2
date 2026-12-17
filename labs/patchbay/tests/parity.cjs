const fs = require('node:fs')
const assert = require('node:assert/strict')
const { execFileSync } = require('node:child_process')
const moduleData = new WebAssembly.Module(fs.readFileSync('dist/patchbay.wasm'))
function boot() {
  const x = new WebAssembly.Instance(moduleData).exports
  x._initialize()
  return x
}
const run = (...args) => execFileSync('./build/patch-pc', args, { encoding: 'utf8' }).trim()
function trace(x) {
  const n = x.pb_total()
  assert(n <= 512)
  const a = new Uint32Array(x.memory.buffer, x.pb_log(0, n), 6 * n)
  return Array.from({ length: n }, (_, i) => a.slice(i * 6, (i + 1) * 6).join(' ')).join('\n')
}
const x = boot()
const events = run('reference', 'build/native.f32')
const buf = fs.readFileSync('build/native.f32')
const ref = new Float32Array(buf.buffer, buf.byteOffset, buf.byteLength / 4)
x.pb_command(1, 1)
x.pb_command(0, 60, 101)
let max = 0,
  energy = 0,
  diff = 0
for (let t = 0; t < 375; t++) {
  const samples = new Float32Array(x.memory.buffer, x.pb_render(128), 768)
  for (let i = 0; i < 768; i++) {
    const delta = Math.abs(samples[i] - ref[t * 768 + i])
    max = Math.max(max, delta)
    energy += samples[i] ** 2
    diff += delta ** 2
  }
}
assert.equal(trace(x), events)
console.log({
  values: ref.length,
  max,
  rms: Math.sqrt(diff / ref.length),
  signal: Math.sqrt(energy / ref.length),
  events: x.pb_total(),
})
assert(energy > 1 && max < 0.00001)
const y = boot()
y.pb_edit()
for (let p = 0; p < 4; p++) assert.equal(y.pb_connect(p, 11, 0), 0)
assert.equal(y.pb_submit(), 0)
y.pb_command(7)
y.pb_render(128)
assert.equal(trace(y), run('probe'))
console.log('Native ↔ WASM seven-event score and 6-channel audio pass')
