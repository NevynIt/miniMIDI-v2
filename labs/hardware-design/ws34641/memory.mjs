// Exercise transport boundaries separately from the musical acceptance replay.
import assert from 'node:assert/strict'
import { packGroup, previewPlacement } from '../../apc-emulator/web/standard/native/group.js'
import { origin as base, placement } from '../../apc-emulator/web/standard/native/shared.js'

const pool = { modules: 128 * 1024, buffers: 200 * 1024, other: 0, unit: 1024, panel: false }
const split = { state: 72000, rings: 80000, end: 121000 }
const fields = { target: 'rp2350', format: 'q15', base, entry: base + 1 }
const image = { ...fields, pool, split, bin: new Uint8Array(split.end), fixups: [4, 65536, 71996] }
const words = new DataView(image.bin.buffer)
for (const [i, p] of [1, split.state + 256, split.rings + 64].entries())
  words.setUint32(image.fixups[i], base + p, true)
const destination = base + 1024 * 12
const { bin, payload } = previewPlacement(image, destination)
const view = new DataView(bin.buffer)
assert.equal(view.getUint32(4, true), destination + 1)
assert.equal(view.getUint32(65536, true), base + pool.modules + 256)
assert.equal(view.getUint32(71996, true), base + pool.modules + 8000 + 64)
assert.equal(new DataView(payload.buffer).getUint32(split.state + 4, true), 65536)
assert.equal(payload.byteLength, 72000 + 12 + 56)
assert.equal(placement(image, destination).slots, 71)
assert.throws(() => previewPlacement(image, base + 58 * 1024), /consecutive/)
assert.throws(() => packGroup({ ...image, pool: { ...pool, modules: 65536 } }), /consecutive/)
assert.throws(() => packGroup({ ...image, pool: { ...pool, buffers: 1024 } }), /buffer budget/)
assert.throws(() => packGroup({ ...image, pool: { ...pool, other: 84 * 1024 } }), /more bytes/)
assert.throws(() => packGroup({ ...image, fixups: [4, 4] }), /offset/)
assert.throws(() => packGroup({ ...image, fixups: [72000] }), /offset/)
assert.throws(() => packGroup({ ...image, fixups: [2] }), /offset/)
assert.throws(() => packGroup({ ...image, target: 'rp2040' }), /108 KiB/)
const legacy = { ...fields, bin: image.bin.slice(0, 20), fixups: [4] }
const old = packGroup(legacy)
assert.equal(old.length, 46)
assert.equal(new DataView(old.buffer).getUint32(22, true), 0x47324d4d)
assert.throws(() => packGroup({ ...legacy, bin: image.bin }), /pool/)
console.log('32-bit relocation sites, placement, budgets and MM2G compatibility passed')
