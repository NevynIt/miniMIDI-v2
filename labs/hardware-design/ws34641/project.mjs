// Adapt the editable #33 wizard export with the dual USB wiring from R177.
import { readFile, writeFile } from 'node:fs/promises'
import { load, dump } from '../../../configurator/web/vendor/js-yaml.mjs'
import {
  portableDesign,
  firmwareInput,
  unpackDesign,
} from '../../../configurator/web/model/hardware.mjs'
import { writeDesign, readDesign } from '../../../configurator/web/files.mjs'
import { inspectHardware } from '../../apc-emulator/web/standard/designer/hardware.js'
const [, , source, dir] = process.argv
const project = load(await readFile(source, 'utf8'))
project.plan.settings.cpus[0].mhz = 144
const { design, profiles } = unpackDesign(load(project.hardware))
const board = profiles.find((p) => p.id === 'bench_usbC')
if (!board || project.plan.settings.tracks.length !== 14)
  throw Error('Expected the complete build 33 rack.')
const pc = design.components.find((c) => c.profile === 'usbDevice')
if (pc) {
  const u = pc.usb
  if (
    u.processor !== 'main' ||
    u.controller !== 'pio' ||
    u.connector !== 'USB-C 9' ||
    u.pins?.dp !== 'GP12' ||
    u.pins?.dm !== 'GP13'
  )
    throw Error('Check the Board Live USB device route.')
} else {
  board.usb.add.pio = ['device', 'host']
  board.wiring.pins.push('GP16')
  board.wiring.reserved.push('GP16')
  board.revision = 2
  design.components.find((c) => c.id === 'main').revision = 2
  profiles.push(
    load(
      await readFile(
        new URL('../../../configurator/web/catalogue/usbDevice.yaml', import.meta.url),
        'utf8',
      ),
    ),
  )
  design.components.push({
    id: 'computer',
    profile: 'usbDevice',
    revision: 1,
    usb: {
      processor: 'main',
      controller: 'pio',
      connector: 'USB-C 9',
      pins: { dp: 'GP12', dm: 'GP13' },
    },
  })
}
design.name = 'WS34641 · MPK mini mk3 + USB audio + Board Live'
const notes = [
  'Port 6 beside BOOT hosts the hub. Program the board on this port before attaching the hub.',
  'Port 9 uses GP12 D+ and GP13 D− on PIO0 SM0–2 and DMA0 for the PC monitor. GP16 is the PIO1 status light.',
  'Use one supply path. Check available current and prevent USB backfeed. The PC may supply power through port 9.',
  'Full-speed UAC1 stereo PCM16, 48 kHz, adaptive or synchronous OUT without feedback. One MIDI keyboard, cable 0.',
  'Use MPK channel 1 for keys and channel 10 for Kit. Set K1–K5 to absolute CC 70–74.',
]
design.extensions.bench = {
  version: 1,
  number: '33',
  trial:
    'Play the physical MPK and a virtual controller together. Listen to the same rack on USB and in Board Live.',
  bom: [
    'Waveshare RP2350-USB-C 34641',
    'Compatible USB hub',
    'Akai MPK mini mk3',
    'UAC1 stereo USB playback adapter',
    'USB data cable',
  ],
  wires: [
    ['Port 6', 'USB hub'],
    ['Hub', 'MPK mini mk3'],
    ['Hub', 'USB audio OUT'],
    ['Port 9', 'PC · GP12/13'],
  ].map(([from, to]) => ({ from, to, kind: 'bus' })),
  notes,
  scope:
    'Dual USB performance image. Physical compatibility and sustained timing require a bench check.',
}
design.extensions.boardGuide = { review: [...notes] }
const file = await writeDesign(portableDesign(design, profiles, {}))
firmwareInput(await readDesign(file))
const info = await inspectHardware(file)
if (info.requiresReview) throw Error(JSON.stringify(info.review))
project.hardware = await file.text()
await writeFile(dir + '/WS34641-Hardware.yaml', project.hardware)
await writeFile(dir + '/WS34641-Steps.yaml', dump(project, { noRefs: true, lineWidth: 120 }))
const rack = project.plan.rack
rack.name = 'MPK + APC · Live'
const remove = ['n7', 'n8']
rack.nodes = rack.nodes.filter((n) => !remove.includes(n.id))
rack.cables = rack.cables.filter((c) => !remove.includes(c.from) && !remove.includes(c.to))
let index = 30
for (const from of ['n1', 'n2', 'n4', 'n5'])
  for (const to of ['n9', 'n10'])
    rack.cables.push({
      id: 'c' + ++index,
      from,
      out: 'keys',
      to,
      in: 'notes',
      on: true,
      switchable: false,
    })
for (const field of ['tracks', 'jobs'])
  project.plan.settings[field] = project.plan.settings[field].filter(
    (t) => !remove.includes(t.from || t.id),
  )
delete project.plan.schedule
delete project.plan.memory
delete project.plan.buffers
await writeFile(dir + '/WS34641-Live.yaml', dump(project, { noRefs: true, lineWidth: 120 }))
