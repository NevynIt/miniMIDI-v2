import { example } from '../native/projects.js'
// The compiler runs on the same origin as its workers. The parent only supplies
// catalogue keys and Hardware Designer files. Never accept C++ or build settings.
import { preview } from '../native/test-group.js'
import * as compiler from './prepare.js'

const origin =
  location.port === '8103' ? location.origin.replace(/:8103$/, ':8115') : location.origin
const m = RackModel
const choices = { surfaces: [], sounds: [], effects: [], midi: [] }
for (const t of Object.values(m.types)) {
  const single = (kind) =>
    t.inputs.in === kind &&
    t.outputs.out === kind &&
    Object.values(t.inputs).filter((v) => v !== 'parameter').length === 1
  const group =
    t.group === 'Surfaces' && (t.outputs.keys || t.outputs.out) === 'midi'
      ? 'surfaces'
      : t.kind === 'generator' && t.inputs.notes === 'midi' && t.outputs.sound === 'audio'
        ? 'sounds'
        : t.group === 'Audio' && single('audio')
          ? 'effects'
          : t.group === 'MIDI' && (single('midi') || t.key === 'arp')
            ? 'midi'
            : null
  if (group)
    choices[group].push({
      key: t.key,
      name: t.name,
      family: t.patch?.engine || '',
      usbMidi: !!t.usbMidi,
      cc: t.parameters.cc?.value,
      parameters: Object.keys(t.parameters),
      ...(t.key === 'filter' && { range: [t.parameters.low.value, t.parameters.high.value] }),
    })
}
function makeRack(options) {
  const { surfaces, sounds, effects, midi, sequence, bridge, tempo } = options
  for (const [group, list] of Object.entries(choices)) {
    const keys = options[group]
    if (
      !Array.isArray(keys) ||
      new Set(keys).size !== keys.length ||
      keys.some((k) => !list.some((t) => t.key === k))
    )
      throw Error('Choose a listed module.')
  }
  if (!Number.isInteger(tempo) || tempo < 30 || tempo > 300)
    throw Error('Use a tempo from 30 to 300 BPM.')
  if (!sounds.length && effects.length) throw Error('Choose a sound before adding audio effects.')
  const rack = m.blank(
    'Guided ' + (sounds.length ? m.types[sounds[0]].name : sequence ? 'sequencer' : 'MIDI bridge'),
  )
  const add = (key) => m.add(rack, key)
  const link = ([from, pin], to, input) => m.wire(rack, from.id, pin, to.id, input)
  let pads
  if (
    options.mpkKit &&
    (!surfaces.includes('mpkMini3') || !sounds.includes('sound.kit') || sounds.length < 2)
  )
    throw Error('Choose MPK mini mk3, Kit and a melodic sound.')
  let notes = surfaces.map((key) => {
    const node = add(key)
    if (m.types[key].usbMidi) {
      const params = options.ports?.[key]
      if (params) {
        node.values.channel = params.channel
        node.values.cc = params.cc
      }
    }
    if (key === 'mpkMini3' && options.mpkKit) {
      node.label = 'MPK keys'
      node.values.channel = 1
      pads = add(key)
      pads.label = 'MPK pads'
      pads.values.channel = 10
    }
    // APC pad indices start at zero. Put the middle pads in the piano register.
    if (key === 'apc' || key === 'apcMk2') node.values.offset = 36
    return [node, m.types[key].outputs.keys ? 'keys' : 'out']
  })
  if (!notes.length)
    notes = options.bindings?.length ? [[add('midiKeys'), 'keys']] : [[add('midiIn'), 'out']]
  const pipe = (key, input = 'in', output = 'out') => {
    const node = add(key)
    for (const src of notes) link(src, node, input)
    notes = [[node, output]]
    return node
  }
  if (bridge) {
    const out = add('midiOut')
    if (pads) link([pads, 'keys'], out, 'in')
    for (const src of notes) link(src, out, 'in')
  }
  if (sequence)
    Object.assign(pipe('sequencer', 'record', 'play').values, {
      tempo,
      length: 32,
      mode: options.overdub === true ? 2 : 5,
    })
  for (const key of midi) pipe(key, key === 'arp' ? 'notes' : 'in')
  if (!sounds.length && (!bridge || sequence || midi.length)) pipe('midiOut')
  if (sounds.length) {
    const pool = sounds.filter((k) => !pads || k !== 'sound.kit')
    const lists = options.layerLists
    if (
      lists &&
      (!Array.isArray(lists) ||
        lists.some(
          (list) =>
            !Array.isArray(list) ||
            !list.length ||
            list.length !== new Set(list).size ||
            list.some((k) => !pool.includes(k)),
        ))
    )
      throw Error('Pick at least one instrument for each layer. Kit on MPK pads is separate.')
    const count = lists ? lists.length : Math.min(pool.length, options.registers ?? 2)
    if (!Number.isInteger(count) || count < 1 || count > 4)
      throw Error('Choose one to four registers.')
    const layers = []
    const page = (name) => {
      const entry = { name, controls: [] }
      rack.pages.push(entry)
      return entry
    }
    const play = rack.pages[0]
    for (let i = 0; i < count; i++) {
      const choices = lists?.[i] || pool
      const node = add(lists ? choices[0] : pool[i])
      if (lists) node.layerList = true
      if (choices.some((k) => m.types[k].patch?.sample)) {
        const sample = options.samples?.[lists ? i : 0]
        if (!sample) throw Error('Choose a WAV file for layer ' + (i + 1))
        node.sample = { path: sample.path, root: sample.root, kib: sample.kib }
      }
      node.values.level = Math.floor(90 / (count + Number(!!pads)))
      if (lists || pool.length > 1) {
        node.label = 'Register ' + (i + 1)
        node.choices = [...choices]
        node.switchable = true
        node.on = i === 0
        m.bind(play, node.id, 'toggle', 9 + i, { label: node.label })
        let programs
        if (choices.length > 1)
          choices.forEach((choice, j) => {
            if (!(j % 32)) programs = page(node.label + ' · ' + (1 + (j >> 5)))
            m.bind(programs, node.id, 'select', 1 + (j % 32), {
              choice,
              label: m.types[choice].name.slice(0, 20),
            })
          })
      }
      for (const src of notes) link(src, node, 'notes')
      layers.push([node, 'sound'])
    }
    if (pads) {
      const kit = add('sound.kit')
      kit.values.level = Math.floor(90 / (count + 1))
      link([pads, 'keys'], kit, 'notes')
      layers.push([kit, 'sound'])
    }
    let signal = layers[0]
    if (layers.length > 1) {
      const mix = add('audioChannel')
      for (const src of layers) link(src, mix, 'in')
      signal = [mix, 'out']
    }
    for (const key of [...effects, 'audioOut']) {
      const node = add(key)
      if (key !== 'audioOut') {
        node.switchable = true
        node.on = effects.length === 1
        m.bind(play, node.id, 'toggle', 33 + effects.indexOf(key), { label: m.types[key].name })
      }
      link(signal, node, 'in')
      signal = [node, 'out']
    }
  }
  // Reuse ordinary editable CC nodes and parameter cables, also when the
  // project is reopened in Firmware Designer or compiled for ARM.
  if (options.bindings) {
    if (!Array.isArray(options.bindings)) throw Error('Invalid MIDI controls.')
    for (const { module, pin, channel, cc } of options.bindings) {
      const target = rack.nodes.find((n) => n.module === module)
      if (!target || ![...sounds, ...effects].includes(module))
        throw Error('Choose a sound or effect for the control.')
      const spec = m.types[module].parameters[pin]
      if (!spec || !Number.isFinite(spec.min)) throw Error('Choose a listed parameter.')
      const control = add('cc')
      Object.assign(control, { cc, channel, min: spec.min, max: spec.max })
      link([control, 'value'], target, pin)
    }
  }
  return rack
}
const yaml = (data) =>
  new Blob([rackYaml.dump(data, { noRefs: true, lineWidth: 120 })], { type: 'application/yaml' })
async function plan({ hardware, selection }) {
  const info = await compiler.inspect(hardware)
  const target = compiler.processor(info)
  const rack = makeRack(selection)
  const graph = m.compile(rack)
  const hardwareText = await hardware.text()
  const components = rackYaml.load(hardwareText, { schema: rackYaml.JSON_SCHEMA }).components
  const primary = components.find((c) => c.id === info.primary)
  const settings = { ...BlockPlan.fresh(), board: target || 'rp2350' }
  const waveshare = compiler.performanceBoard(info)
  if (waveshare) settings.cpus = [compiler.performanceCPU(waveshare)]
  const sampled = rack.nodes.filter((n) => n.sample).map((n) => n.sample)
  if (sampled.length && waveshare === 'RP2040-PiZero') {
    const cpu = settings.cpus[0]
    cpu.otherKiB = compiler.sampleBudget(sampled)
    if (!selection.surfaces.some((k) => ['apc', 'apcMk2'].includes(k))) cpu.moduleKiB = 32
  }
  const model = BlockPlan.calculate(graph, settings)
  const performance =
    !!waveshare &&
    model.steps.some(
      (j) =>
        j.run &&
        ['mpkMini3', 'midiKeys', 'circuitTracks', 'microFreak', 'pads8', 'apcMk2', 'apc'].includes(
          j.module,
        ),
    ) &&
    model.steps.some((j) => j.run && j.module === 'audioOut')
  const ctx = {
    graph,
    model,
    name: rack.name,
    types: m.types,
    study: ArmStudy,
    header: globalThis.miniMidiHeader,
  }
  const grid = selection.surfaces.some((k) => k === 'apc' || k === 'apcMk2')
  const events = grid ? '12 100\n19 86' : '48 100\n55 86'
  const input = { mode: 'rack', slot: 1, id: rack.nodes[0].module, events }
  const plan = BlockPlan.exportPlan(model, rack)
  const project = target
    ? yaml({ format: 'miniMIDI.firmware-project', version: 1, plan, input, hardware: hardwareText })
    : null
  const stock = info.processors.length === 1 && ['pico', 'pico2'].includes(primary?.profile)
  const reasons = [...model.reasons]
  if (!plan.memory[0].fits && !reasons.length)
    reasons.push('The selected modules do not fit the planned memory. Try fewer sounds or effects.')
  const time = model.steps.filter((j) => j.run).reduce((sum, j) => sum + j.cost, 0)
  const result = {
    project,
    rack: yaml(rack),
    memory: plan.memory[0],
    time,
    reasons,
    notes: model.warnings,
    stock,
    review: info.review,
    target,
    chain: rack.nodes.map((n) =>
      n.choices.length > 1
        ? n.label + ' (' + n.choices.length + ' choices)'
        : n.module === 'mpkMini3' && selection.mpkKit
          ? n.label
          : m.types[n.module].name,
    ),
    performance,
    canBuild:
      (stock || performance) &&
      !!target &&
      !info.requiresReview &&
      !reasons.length &&
      (!sampled.length || (performance && waveshare === 'RP2040-PiZero')),
  }
  return { ctx, input, info, result, grid, selection }
}
// A live performance runs the same local project as the half-second test.
// Requests only name an existing plan. Never accept source code from the parent.
let instrument
async function compileLive(session) {
  const { ctx } = session
  const src = await compiler.source(ctx, {
    ...session.input,
    performance: session.result.performance,
  })
  const bin = await compiler.compileWasm(src)
  if (src.layout.samples?.length) {
    const { mediaImage } = await import('./sample-media.js')
    const lists = session.selection.layerLists
    const files = {}
    for (const s of src.layout.samples) {
      const index = lists ? session.ctx.graph.nodes.get(s.id).label.match(/(\d+)$/)?.[1] || 1 : 1
      files[s.id] = session.selection.samples?.[index - 1]?.file
    }
    src.previewMedia = await mediaImage(src.layout.samples, files)
  }
  if (current !== session) throw Error('The active plan changed.')
  return { src, bin }
}
async function compiled(session) {
  if (session.result.reasons.length) throw Error(session.result.reasons.join(' '))
  // One source and one WebAssembly compilation per plan, even when the
  // diagnostic, the live player and an ARM build are requested concurrently.
  session.build ??= compileLive(session).catch((error) => {
    session.build = null
    throw error
  })
  return session.build
}
async function compileInstrument() {
  const project = await example('instrument')
  return compiler.compileWasm(project)
}
let current, latest
async function handle({ action, id, data }) {
  if (action === 'importSample') {
    const { sampleImport } = await import('./sample-media.js')
    return sampleImport(data)
  }
  if (action === 'plan') {
    latest = id
    current = null
    const next = await plan(data)
    if (latest !== id) throw Error('Settings changed.')
    current = { ...next, id }
    return next.result
  }
  if (!current || current.id !== data.plan)
    throw Error('Review your choices again before compiling.')
  const session = current
  const { ctx, info, result } = session
  if (action === 'live') {
    const { src, bin } = await compiled(session)
    const result = {
      bin,
      grid: session.grid,
      format: src.format,
      tempo: session.selection.tempo,
      midiInputs: src.layout.midiInputs,
      direct: src.layout.direct,
      bank: src.layout.bank,
      media: src.previewMedia,
    }
    if (src.pool?.panel) result.panel = bin
    else {
      instrument ??= compileInstrument().catch((error) => {
        instrument = null
        throw error
      })
      result.panel = await instrument
    }
    if (current !== session) throw Error('The active plan changed.')
    return result
  }
  if (!['play', 'build', 'note'].includes(action) || result.reasons.length)
    throw Error('Check the rack before compiling.')
  if (action === 'build' && !result.canBuild)
    throw Error('This hardware has no matching test image.')
  const { src, bin } = await compiled(session)
  let replay
  if (action === 'note') {
    if (!Number.isInteger(data.note) || data.note < 48 || data.note > 60)
      throw Error('Run the rack before playing a note.')
    // Same isolated MM2 replay, with one new key in place of the test chord.
    replay = await preview(
      bin,
      src.format,
      [],
      [[data.note - (session.grid ? 36 : 0), 100]],
      src.previewMedia,
    )
    replay.peak = replay.audio.reduce((a, b) => Math.max(a, Math.abs(b)), 0)
  } else {
    replay = await compiler.run(src, bin)
  }
  const midi = Array.from(replay.first.bytes.slice(128)).flatMap((velocity, n) =>
    velocity ? [n] : [],
  )
  const output = { audio: replay.audio, peak: replay.peak, crc: replay.burst.crc, midi }
  if (action === 'build') {
    const image = await compiler.build(src, ctx.model, info, result.performance, ctx)
    output.uf2 = new Blob([image.music?.uf2 ?? image.uf2], { type: 'application/octet-stream' })
    output.slots = image.slots
    if (image.music) {
      if (image.music.profile)
        output.resident = { profile: image.music.profile, record: image.record }
      output.memory = image.music.memory
      output.bridge = image.music.bridge
    }
  }
  return output
}
if (window.parent !== window) {
  const emit = (data) => parent.postMessage({ kind: 'wizard-result', ...data }, origin)
  window.addEventListener('message', async (event) => {
    if (event.origin !== origin || event.source !== parent || event.data?.kind !== 'wizard-command')
      return
    const { id } = event.data
    try {
      emit({ id, result: await handle(event.data) })
    } catch (e) {
      emit({ id, error: e.message })
    }
  })
  emit({ id: 0, result: choices })
}
