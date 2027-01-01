// Link the selected APC implementation and rack together in the shared P0 pool.
import { placement } from '../native/shared.js'
import { assemble, packBoot } from './package.js'
import { hex, Connection } from '../native/protocol.js'
async function asset(url) {
  const r = await fetch(new URL(url, import.meta.url), { cache: 'no-cache' })
  if (!r.ok) throw Error('Missing Waveshare asset ' + url)
  return new Uint8Array(await r.arrayBuffer())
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
    !arm.pool
  )
    throw Error('Use one local Q15 rack without loopback or scene media.')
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
  // Use the compiled sink, including edits made after leaving the wizard.
  // High nibble of the audio count selects the transport in the boot record.
  const bridge = src.layout.direct ? 1 : src.layout.midiSink ? 2 : 0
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
    audioOutputs | (bridge << 4),
    apc?.cable || 0,
    tracks?.cable || 0,
    generic?.cable || 0,
    tempo & 255,
    tempo >> 8,
  ])
  for (const [i, key] of [...sounds, ...fx].entries())
    new TextEncoder().encodeInto(names[key].name, binding.subarray(16 + i * 16, 32 + i * 16))
  const packed = packBoot({ ...src, commands: '', mounts: [hex(binding)] }, arm)
  if (!!apc !== arm.pool.panel) throw Error('Rebuild for the selected controller.')
  const memory = placement(arm, src.destination)
  const host = assemble(await asset(firmware.pioHost ? 'ws34641-pio-host.uf2' : 'ws34641-host.uf2'), 'rp2350', packed.record, 0x20000)
  if (host.end > firmware.flashBytes) throw Error('Out of Waveshare flash.')
  return { ...host, packed, memory, bridge, mpk: physical, apc: !!apc, tracks: !!tracks, knobs, first }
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
