// The compiler runs on the same origin as its workers. The parent only supplies
// catalogue keys and Hardware Designer files. Never accept C++ or build settings.
import { preview } from '../native/test-group.js'
import * as compiler from './prepare.js'

const origin = location.port === '8103' ? location.origin.replace(/:8103$/, ':8115') : location.origin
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
  if (group) choices[group].push({ key: t.key, name: t.name, family: t.patch?.engine || '' })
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
  let notes = surfaces.map((key) => {
    const node = add(key)
    // APC pad indices start at zero. Put the middle pads in the piano register.
    if (key === 'apc' || key === 'apcMk2') node.values.offset = 36
    return [node, m.types[key].outputs.keys ? 'keys' : 'out']
  })
  if (!notes.length) notes = [[add('midiIn'), 'out']]
  const pipe = (key, input = 'in', output = 'out') => {
    const node = add(key)
    for (const src of notes) link(src, node, input)
    notes = [[node, output]]
    return node
  }
  if (bridge) {
    const out = add('midiOut')
    for (const src of notes) link(src, out, 'in')
  }
  if (sequence) pipe('sequencer', 'record', 'play').values.tempo = tempo
  for (const key of midi) pipe(key, key === 'arp' ? 'notes' : 'in')
  if (!sounds.length && (!bridge || sequence || midi.length)) pipe('midiOut')
  if (sounds.length) {
    const layers = sounds.map((key) => {
      const node = add(key)
      node.values.level = Math.max(1, Math.floor(90 / sounds.length))
      for (const src of notes) link(src, node, 'notes')
      return [node, 'sound']
    })
    let signal = layers[0]
    if (layers.length > 1) {
      const mix = add('audioChannel')
      for (const src of layers) link(src, mix, 'in')
      signal = [mix, 'out']
    }
    for (const key of [...effects, 'audioOut']) {
      const node = add(key)
      link(signal, node, 'in')
      signal = [node, 'out']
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
  const model = BlockPlan.calculate(graph, { ...BlockPlan.fresh(), board: target || 'rp2350' })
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
  const hardwareText = await hardware.text()
  const project = target
    ? yaml({ format: 'miniMIDI.firmware-project', version: 1, plan, input, hardware: hardwareText })
    : null
  const components = rackYaml.load(hardwareText, { schema: rackYaml.JSON_SCHEMA }).components
  const primary = components.find((c) => c.id === info.primary)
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
    chain: rack.nodes.map((n) => m.types[n.module].name),
    canBuild: stock && !!target && !info.requiresReview && !reasons.length,
  }
  return { ctx, input, info, result, grid }
}
let current, latest
async function handle({ action, id, data }) {
  if (action === 'plan') {
    latest = id
    current = null
    const next = await plan(data)
    if (latest !== id) throw Error('Settings changed.')
    current = { ...next, id }
    return next.result
  }
  if (!current || current.id !== data.plan) throw Error('Review your choices again before compiling.')
  const session = current
  const { ctx, input, info, result } = session
  if (!['play', 'build', 'note'].includes(action) || result.reasons.length)
    throw Error('Check the rack before compiling.')
  if (action === 'build' && !result.canBuild) throw Error('This hardware has no matching test image.')
  let replay, src
  if (action === 'note') {
    if (!session.wasm || !Number.isInteger(data.note) || data.note < 48 || data.note > 60)
      throw Error('Run the rack before playing a note.')
    // Same isolated MM2 replay, with one new key in place of the test chord.
    replay = await preview(session.wasm, 'q15', [], [[data.note - (session.grid ? 36 : 0), 100]])
    replay.peak = replay.audio.reduce((a, b) => Math.max(a, Math.abs(b)), 0)
  } else {
    src = await compiler.source(ctx, input)
    replay = await compiler.run(src)
    session.wasm = replay.wasm
  }
  const midi = Array.from(replay.first.bytes.slice(128)).flatMap((velocity, n) => (velocity ? [n] : []))
  const output = { audio: replay.audio, peak: replay.peak, crc: replay.burst.crc, midi }
  if (action === 'build') {
    const image = await compiler.build(src, ctx.model, info)
    output.uf2 = new Blob([image.uf2], { type: 'application/octet-stream' })
    output.slots = image.slots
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
