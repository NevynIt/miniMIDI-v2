// Bundle the existing APC1 controller and the just-built rack as independent
// MM2 groups. Their relocations and private state belong to separate images.
import { assemble, packBoot } from './package.js'
import { hex, crc32, Connection } from '../native/protocol.js'
async function asset(url) {
  const r = await fetch(new URL(url, import.meta.url))
  if (!r.ok) throw Error('Missing Waveshare asset ' + url)
  return new Uint8Array(await r.arrayBuffer())
}
function controller(image) {
  const view = new DataView(image.buffer)
  const pages = []
  for (let i = 512; i < image.length; i += 512) {
    const addr = view.getUint32(i + 12, true)
    if (addr < 0x10010000) continue
    if (addr !== 0x10010000 + pages.length || view.getUint32(i + 28, true) !== 0xe48bff59)
      throw Error('Unexpected APC1 boot layout.')
    pages.push(...image.subarray(i + 32, i + 288))
  }
  const body = Uint8Array.from(pages),
    d = new DataView(body.buffer)
  const u = (i) => d.getUint32(i, true)
  const end = 32 + u(8) + u(12) + u(16) + 8 * u(20) + 128
  if (
    u(0) !== 0x3142464d ||
    end > body.length ||
    u(28) !== crc32(body.subarray(32, end), crc32(body.subarray(0, 28)))
  )
    throw Error('APC1 boot data failed validation.')
  return body.slice(0, end)
}
export async function makeBoard(src, firmware, names, tempo) {
  const arm = firmware.arm
  if (
    arm.target !== 'rp2350' ||
    src.root !== 'rack' ||
    src.format !== 'q15' ||
    src.circuit ||
    src.mounts.length ||
    src.layout.loopback ||
    src.destination !== 0x20010000
  )
    throw Error('Use one local Q15 rack at M1 without loopback or scene media.')
  const { bank, midiInputs, audioOutputs } = src.layout
  const mpk = midiInputs.filter((p) => p.module === 'mpkMini3')
  const apc = midiInputs.find((p) => ['apcMk2', 'apc'].includes(p.module))
  const tracks = midiInputs.find((p) => p.module === 'circuitTracks')
  const generic = midiInputs.find((p) => p.module === 'midiKeys')
  const physical = mpk.length > 0
  if (!physical && generic) mpk.push(generic)
  if (!mpk.length || mpk.length > 2 || !mpk[0].cable || !audioOutputs)
    throw Error('Choose MPK mini mk3, optional pad split and an audio output.')
  const sounds = bank?.sounds || [],
    fx = bank?.inserts || []
  const binding = new Uint8Array(16 + 16 * (sounds.length + fx.length))
  const first = mpk[0].cc
  const knobs =
    physical &&
    first <= 112 &&
    !src.layout.inputs.some((p) => p.cc >= first && p.cc < first + 2 + fx.length)
  binding.set([
    77,
    80,
    75,
    49,
    mpk[0].cable,
    mpk[1]?.cable || 0,
    sounds.length,
    bank?.count || 0,
    fx.length,
    knobs ? first : 255,
    audioOutputs,
    apc?.cable || 0,
    tracks?.cable || 0,
    generic?.cable || 0,
    tempo & 255,
    tempo >> 8,
  ])
  for (const [i, key] of [...sounds, ...fx].entries())
    new TextEncoder().encodeInto(names[key].name, binding.subarray(16 + i * 16, 32 + i * 16))
  const { record } = packBoot({ ...src, commands: '', mounts: [hex(binding)] }, arm)
  const panel = apc ? controller(await asset('../usb/apc-live-waveshare-rp2350-usb-c.uf2')) : null
  const body = new Uint8Array(panel ? 0x20000 + panel.length : record.length)
  body.set(record)
  if (panel) body.set(panel, 0x20000)
  const host = assemble(await asset('ws34641-host.uf2'), 'rp2350', body, 0x20000)
  if (host.end > 2097152) throw Error('Out of Waveshare flash.')
  return { ...host, mpk: physical, apc: !!apc, tracks: !!tracks, knobs, first }
}
export async function requestBoot(port) {
  const link = new Connection(port)
  const who = await link.open()
  try {
    if (who.target !== 'rp2350' || who.live) throw Error('Choose an idle RP2350 MM2 receiver.')
    if (!confirm('Restart RP2350 ' + who.uid + ' in BOOTSEL? Confirm this is your Waveshare 34641.'))
      return false
    await link.ok('bootsel')
    return true
  } finally {
    await link.close().catch(() => {})
  }
}
export async function writeDrive(dir, uf2) {
  const info = await (await (await dir.getFileHandle('INFO_UF2.TXT')).getFile()).text()
  if (!/RP2350/i.test(info)) throw Error('Select the RP2350 BOOTSEL volume with INFO_UF2.TXT.')
  if (
    !confirm(
      'Install this rack on Waveshare 34641? This replaces the current flash firmware and MM2 serial receiver.',
    )
  )
    return false
  const file = await dir.getFileHandle('MMRACK.UF2', { create: true })
  const out = await file.createWritable()
  await out.write(uf2)
  await out.close()
  return true
}
