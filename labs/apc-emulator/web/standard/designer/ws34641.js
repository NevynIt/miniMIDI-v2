// Link the selected APC implementation and rack together in the shared P0 pool.
import { placement } from '../native/shared.js'
import { assemble, packBoot } from './package.js'
import { Resident } from '../native/resident.js'
import { hex, Connection } from '../native/protocol.js'
async function asset(url) {
  const r = await fetch(new URL(url, import.meta.url), { cache: 'no-cache' })
  if (!r.ok) throw Error('Missing Waveshare asset ' + url)
  return new Uint8Array(await r.arrayBuffer())
}
export async function makeBoard(src, firmware, names, tempo) {
  const arm = firmware.arm
  if (
    !['rp2040','rp2350'].includes(arm.target) ||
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
  const micro = midiInputs.find((p) => p.module === 'microFreak')
  const pads = midiInputs.find((p) => p.module === 'pads8')
  const physical = mpk.length > 0
  const primary = physical ? 2 : generic ? 4 : tracks ? 3 : micro ? 5 : pads ? 6 : 0
  const input = [apc, apc, mpk[0], tracks, generic, micro, pads][primary]
  if (!input?.cable || mpk.length > 2 || !audioOutputs)
    throw Error('Choose a MIDI instrument and an audio output.')
  const sounds = bank?.sounds || [],
    fx = bank?.inserts || []
  // Use the compiled sink, including edits made after leaving the wizard.
  // High nibble of the audio count selects the transport in the boot record.
  const bridge = src.layout.direct ? 1 : src.layout.midiSink ? 2 : 0
  const binding = new Uint8Array(20 + 16 * (sounds.length + fx.length))
  binding.set([micro?.cable || 0, pads?.cable || 0, primary, 0], binding.length - 4)
  binding.set([
    77,
    80,
    75,
    49,
    input.cable,
    mpk[1]?.cable || 0,
    sounds.length,
    bank?.count || 0,
    fx.length,
    255, // CC assignments are part of the compiled rack.
    audioOutputs | (bridge << 4),
    apc?.cable || 0,
    tracks?.cable || 0,
    generic?.cable || 0,
    tempo & 255,
    tempo >> 8,
  ])
  for (const [i, key] of [...sounds, ...fx].entries())
    new TextEncoder().encodeInto(names[key].name, binding.subarray(16 + i * 16, 32 + i * 16))
  const mounts=[hex(binding)]
  const media=src.layout.samples
  if(media?.length){
    const data=[77,77,83,49,media.length]
    for(const entry of media){
      const path=new TextEncoder().encode(entry.path)
      data.push(entry.kib,entry.root,+entry.stream,path.length,...path)
    }
    mounts.push(hex(new Uint8Array(data)))
  }
  const packed = packBoot({ ...src, commands: '', mounts }, arm)
  if (!!apc !== arm.pool.panel) throw Error('Rebuild for the selected controller.')
  const memory = placement(arm, src.destination)
  const template = arm.target === 'rp2040'
    ? firmware.pioHost?'rp2040-pizero.uf2':'rp2040-usb.uf2'
    : firmware.pioHost ? 'ws34641-pio-host.uf2' : 'ws34641-host.uf2'
  const host = assemble(await asset(template), arm.target, packed.record, 0x20000)
  if (host.end > firmware.flashBytes) throw Error('Out of Waveshare flash.')
  return { ...host, packed, memory, profile:arm.target==='rp2040'?template.slice(0,-4):null, bridge, mpk: physical, apc: !!apc, tracks: !!tracks, inputs: [...new Set(midiInputs.map(p => names[p.module].name))] }
}
export async function requestBoot(port, target, board) {
  const link = target==='rp2040'?new Resident(port):new Connection(port)
  const who = await link.open()
  try {
    if(who.profile && who.profile!==(board==='RP2040-PiZero'?'rp2040-pizero':'rp2040-usb'))
      throw Error('Select the serial port for '+board+'.')
    if (!who.profile && (who.target !== target || who.live)) throw Error('Choose an idle ' + target.toUpperCase() + ' MM2 receiver.')
    if (!confirm('Restart ' + (who.uid||who.profile) + ' in BOOTSEL? Confirm this is your ' + board + '.'))
      return false
    await link.ok('bootsel')
    return true
  } finally {
    await link.close().catch(() => {})
  }
}
export async function writeDrive(dir, uf2, target, board) {
  const info = await (await (await dir.getFileHandle('INFO_UF2.TXT')).getFile()).text()
  const matches = target === 'rp2040' ? /RP2040|RPI-RP2\b/i.test(info) && !/RP2350/i.test(info) : /RP2350/i.test(info)
  if (!matches) throw Error('Select the ' + target.toUpperCase() + ' BOOTSEL volume with INFO_UF2.TXT.')
  if (
    !confirm(
      'Install this rack on ' + board + '? This replaces the current flash firmware and MM2 serial receiver.',
    )
  )
    return false
  const file = await dir.getFileHandle('MMRACK.UF2', { create: true })
  const out = await file.createWritable()
  await out.write(uf2)
  await out.close()
  return true
}
