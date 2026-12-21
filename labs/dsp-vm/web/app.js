import { inspectImage } from './hex.js'
import { paths } from './flow.js'
import { Engine, moduleFor } from './engine.js'
import { generate, paint, wav, spectrum } from './audio.js'

const $ = (id) => document.getElementById(id)
const editor = $('sourceText')
let active,
  revision = 0,
  draft = '',
  view = 'source',
  displayHex,
  selected = 0,
  bp = -1,
  dirty = false
let ctx,
  node,
  source,
  mic,
  clip,
  analysers,
  recording,
  recordFrames = 0
let frozen,
  debug,
  spec = false,
  previewData,
  previewUrl = [],
  captureRev = 0
const rate = () => ctx?.sampleRate || 48000
const send = (kind, data = {}) => node?.port.postMessage({ kind, ...data })
function notice(msg = '') {
  $('notice').hidden = !msg
  $('notice').textContent = msg
}
function report(e) {
  notice(e.message || String(e))
}
function bind(id, fn, event = 'click') {
  $(id).addEventListener(event, async (ev) => {
    try {
      await fn(ev)
    } catch (e) {
      report(e)
    }
  })
}
function button(text, fn) {
  const b = document.createElement('button')
  b.textContent = text
  b.onclick = fn
  return b
}
function download(name, blob) {
  const a = document.createElement('a')
  a.href = URL.createObjectURL(blob)
  a.download = name
  a.click()
  setTimeout(() => URL.revokeObjectURL(a.href), 3000)
}
function fmt(v) {
  return Number.isFinite(v) ? String(+v.toPrecision(6)) : '—'
}
function esc(s) {
  return s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;')
}
function syncEditor() {
  $('numbers').style.transform = 'translateY(' + -editor.scrollTop + 'px)'
  $('highlight').style.transform = 'translate(' + -editor.scrollLeft + 'px,' + -editor.scrollTop + 'px)'
}
function lineAt(pc) {
  if (!active) return 0
  return view === 'source' ? active.code[pc]?.line : active.binaryLines[pc]
}
function selectedPC() {
  if (!selected || (dirty && view === 'source')) return -1
  return active.code.findIndex((_, pc) => lineAt(pc) === selected)
}
function highlight() {
  if (view === 'hex') {
    displayHex(selectedPC(), bp)
    return
  }
  const lines = editor.value.split('\n'),
    marked = bp < 0 ? 0 : lineAt(bp)
  let html = '',
    nums = ''
  lines.forEach((s, i) => {
    const cls = i + 1 === marked ? 'marked' : i + 1 === selected ? 'here' : ''
    nums += '<span class="' + cls + '">' + (i + 1) + '</span>'
    const k = s.search(/[;#]/),
      body = esc(k < 0 ? s : s.slice(0, k)),
      comment = k < 0 ? '' : '<i>' + esc(s.slice(k)) + '</i>'
    html +=
      '<div class="' +
      cls +
      '">' +
      body
        .replace(/^(\s*)(\.?\w+:?)/, '$1<strong>$2</strong>')
        .replace(/\b([rixby]\d*|out\d*)\b/gi, '<b>$1</b>')
        .replace(/\b(\d+(?:\.\d+)?)\b/g, '<em>$1</em>') +
      comment +
      '</div>'
  })
  $('highlight').innerHTML = html
  $('numbers').innerHTML = nums
  syncEditor()
}
function selectLine(line) {
  if (!line) return
  selected = line
  if (view !== 'hex') editor.scrollTop = Math.max(0, (line - 1) * 22 - editor.clientHeight * 0.38)
  highlight()
}
function tab(next, pc = selectedPC()) {
  if (!active) return
  view = next
  const hex = view === 'hex'
  $('editorView').hidden = hex
  $('hexPanel').hidden = !hex
  for (const id of ['source', 'binary', 'hex']) {
    $(id + 'Tab').classList.toggle('active', view === id)
    $(id + 'Tab').setAttribute('aria-pressed', String(view === id))
  }
  selected = 0
  if (hex) {
    displayHex = inspectImage(active, (i) => selectLine(lineAt(i)))
    if (pc < 0) pc = captureRev === revision && debug?.f.pc() >= 0 ? debug.f.pc() : 0
  } else {
    editor.readOnly = view === 'binary'
    editor.value = editor.readOnly ? active.listing : draft
    if (dirty && !editor.readOnly) pc = -1
  }
  if (pc >= 0) {
    const line = lineAt(pc)
    if (!hex) {
      const start = editor.value.split('\n', line - 1).reduce((n, s) => n + s.length + 1, 0)
      editor.setSelectionRange(start, start)
    }
    selectLine(line)
  } else highlight()
}
editor.onscroll = syncEditor
editor.oninput = () => {
  draft = editor.value
  dirty = draft !== active?.source
  highlight()
  $('status').textContent = dirty ? 'Draft' : node ? 'Live' : 'Ready'
}
editor.onclick = () => {
  selected = editor.value.slice(0, editor.selectionStart).split('\n').length
  highlight()
}
editor.onkeydown = (e) => {
  if ((e.metaKey || e.ctrlKey) && e.key === 'Enter') {
    e.preventDefault()
    $('apply').click()
  }
  if (e.key === 'Tab' && view === 'source') {
    e.preventDefault()
    editor.setRangeText('  ', editor.selectionStart, editor.selectionEnd, 'end')
    editor.oninput()
  }
}
for (const name of ['source', 'binary', 'hex']) bind(name + 'Tab', () => tab(name))
function postProgram(keep) {
  send('load', {
    image: active.image,
    rev: revision,
    keep,
    meters: active.regs.filter((r) => r.type === '.meter').map((r) => r.id),
  })
  for (const [id, value] of active.values) send('value', { id, value })
  sendMix()
}
function setStatus() {
  $('status').classList.toggle('on', !!node)
  $('status').textContent = node ? 'Live' : 'Ready'
  $('play').disabled = !!node
  $('stop').disabled = !node
  $('capture').textContent = node ? '◎　Capture' : '◎　Debug block'
  $('stats').textContent = active.code.length + ' ops · ' + active.image.length + ' B · ' + active.profile
}
async function apply(data = draft, keep = $('keep').checked, profile = $('profile').value) {
  const module = await moduleFor(profile)
  let engine
  try {
    engine = new Engine(module).build(data, rate())
  } catch (e) {
    const line = e.message.match(/Line (\d+)/)
    if (line && data === draft) {
      tab('source', -1)
      selectLine(+line[1])
    }
    throw e
  }
  const meta = engine.metadata(),
    binaryLines = []
  meta.listing.split('\n').forEach((line, i) => {
    if (line.startsWith('  ')) binaryLines.push(i + 1)
  })
  const sourceText = typeof data === 'string' ? data : meta.listing
  // Imported bytecode has no original source. Show its canonical line numbers.
  if (typeof data !== 'string') meta.code.forEach((op, i) => (op.line = binaryLines[i]))
  const old = active,
    values = new Map()
  stopAudition()
  for (const r of meta.regs.filter((r) => r.type === '.param')) {
    const prev =
      keep &&
      old?.regs.find(
        (q) => q.type === r.type && q.name === r.name && q.lo === r.lo && q.hi === r.hi && q.unit === r.unit,
      )
    values.set(r.id, prev ? old.values.get(prev.id) : r.initial)
  }
  if (node && old.profile !== profile) stop()
  active = {
    ...meta,
    engine,
    profile,
    module,
    source: sourceText,
    values,
    image: engine.binary,
    ins: engine.ins,
    outs: engine.outs,
    binaryLines,
  }
  if (!keep && !node) frozen = null
  revision++
  bp = -1
  dirty = false
  draft = sourceText
  $('profile').value = profile
  tab(view === 'hex' ? 'hex' : 'source', -1)
  notice()
  setStatus()
  controls()
  flow()
  if (node && source) {
    if (mic && !active.ins) disconnect()
    else {
      source.disconnect()
      source.connect(node)
      if (active.ins) source.connect(analysers[0])
    }
  }
  $('layout').textContent = active.ins + ' in  /  ' + active.outs + ' out'
  $('break').textContent = 'Set breakpoint'
  $('overlay').hidden = $('difference').hidden = true
  postProgram(keep)
  preview()
  if (frozen && captureRev !== revision) inspect(false)
}
bind('apply', () => apply())
bind('reset', async () => {
  const pending = draft
  await apply(active.source, false)
  if (pending !== active.source) {
    draft = pending
    tab('source', -1)
    editor.oninput()
  }
})
bind(
  'profile',
  async () => {
    try {
      await apply(draft, false)
    } catch (e) {
      $('profile').value = active.profile
      throw e
    }
  },
  'change',
)
async function choose() {
  const name = $('patch').value
  if (!name) return
  if (dirty && !confirm('Replace your draft with this example?')) {
    $('patch').value = ''
    return
  }
  const res = await fetch(new URL('./examples/' + name + '.dsp', import.meta.url))
  if (!res.ok) throw Error('Example unavailable')
  await apply(await res.text(), false)
}
bind('patch', choose, 'change')
let fineMode = false
bind('fine', () => {
  fineMode = !fineMode
  $('fine').ariaPressed = String(fineMode)
  controls()
})
function controls() {
  const panel = $('params')
  panel.replaceChildren()
  for (const r of active.regs) {
    if (r.type !== '.param' && r.type !== '.meter') continue
    const label = document.createElement('label'),
      head = document.createElement('b'),
      out = document.createElement('output'),
      desc = document.createElement('small')
    label.append(head, out)
    head.textContent = r.name
    out.id = 'value' + r.id
    desc.textContent = 'R' + r.id + (r.cc && r.cc !== '-' ? '  /  CC ' + r.cc : '')
    if (r.type === '.param') {
      const slider = document.createElement('input')
      const coarse = r.cc !== '-' && !fineMode
      r.coarse = coarse
      r.desc = desc
      Object.assign(slider, {
        type: 'range',
        min: coarse ? 0 : r.lo,
        max: coarse ? 127 : r.hi,
        step: coarse ? 1 : 'any',
        id: 'control' + r.id,
      })
      slider.setAttribute('aria-label', r.name)
      slider.oninput = () => (coarse ? cc(+r.cc, +slider.value) : setValue(r, +slider.value))
      label.append(slider)
      if (!coarse) {
        const field = document.createElement('input')
        Object.assign(field, { type: 'number', step: 'any', min: r.lo, max: r.hi, id: 'exact' + r.id })
        field.setAttribute('aria-label', r.name + ' exact value')
        field.onchange = () => setValue(r, Math.min(r.hi, Math.max(r.lo, +field.value)))
        label.append(field)
      }
      showValue(r, slider, out, active.values.get(r.id))
    } else out.textContent = '0'
    label.append(desc)
    panel.append(label)
  }
  if (!panel.children.length) panel.textContent = 'No external controls declared.'
}
let previewTimer
function showValue(r, slider, out, value) {
  const f = active.engine.f
  f.control(r.id, value)
  const actual = f.value(r.id)
  let pos = r.position
  if (pos === undefined && r.cc !== '-') {
    pos = 0
    for (let i = 1; i <= 127; i++)
      if (Math.abs(f.mapped(r.id, i) - value) < Math.abs(f.mapped(r.id, pos) - value)) pos = i
  }
  slider.value = r.coarse ? pos : value
  if (!r.coarse) slider.nextSibling.value = value
  out.textContent = fmt(actual) + ' ' + (r.unit === 't60' ? 's' : r.unit)
  r.desc.textContent =
    (r.cc === '-' ? '' : 'CC' + r.cc + ' · ' + (r.position === undefined ? '≈' : '') + pos + ' → ') +
    (r.curve || 'linear') +
    ' → R' +
    r.id +
    (r.unit === 't60' ? ' × ' + f.factor(r.id).toFixed(8) : '')
}
function setValue(r, value, notify = true, pos) {
  r.position = pos
  active.values.set(r.id, value)
  showValue(r, $('control' + r.id), $('value' + r.id), value)
  if (notify) send('value', { id: r.id, value })
  if (!node) {
    clearTimeout(previewTimer)
    previewTimer = setTimeout(() => {
      if (!node) preview()
    }, 90)
  }
}
function meters(values) {
  active.regs
    .filter((r) => r.type === '.meter')
    .forEach((r, i) => ($('value' + r.id).textContent = fmt(values[i])))
}
function flow() {
  const panel = $('flow')
  panel.replaceChildren()
  const probe = new Engine(active.module).build(active.image, rate())
  for (const [id, value] of active.values) probe.f.control(id, value)
  probe.f.start(128, 1)
  const groups = paths(probe, active.code)
  if (!groups.length) panel.textContent = 'No output path reached in the first frame.'
  for (const { sources, ops, outputs } of groups) {
    const row = document.createElement('div')
    const stages = [sources, ...ops.map((op) => [op]), outputs].filter((list) => list.length)
    stages.forEach((stage, i) => {
      if (i) row.append('→')
      const group = document.createElement('span')
      for (const { name, pc } of stage) {
        const b = button(name, () => {
          selectLine(lineAt(pc))
          inspectAt(pc)
        })
        b.title = 'Inspect PC ' + pc
        group.append(b)
      }
      row.append(group)
    })
    panel.append(row)
  }
}
function cc(id, v) {
  if (!Number.isInteger(id) || id < 0 || id > 127 || v < 0 || v > 127) return
  $('cc').value = id
  $('ccValue').value = v
  $('ccOut').value = v
  const targets = active.regs.filter((r) => r.type === '.param' && r.cc === String(id))
  targets.forEach((r) => setValue(r, active.engine.f.mapped(r.id, v), false, v))
  send('cc', { cc: id, value: v })
  notice(targets.length ? '' : 'CC ' + id + ' is unbound. Edit the CC field of .param and Apply.')
}
bind('midiToggle', () => {
  $('midiPanel').hidden = !$('midiPanel').hidden
})
bind('send', () => cc(+$('cc').value, +$('ccValue').value))
bind('ccValue', () => cc(+$('cc').value, +$('ccValue').value), 'input')
let midiAccess
bind('connect', async () => {
  if (!navigator.requestMIDIAccess) throw Error('Web MIDI unavailable. The virtual CC slider works offline.')
  midiAccess = await navigator.requestMIDIAccess()
  const list = $('ports')
  const attach = () => {
    for (const port of midiAccess.inputs.values())
      port.onmidimessage =
        port.id === list.value
          ? ({ data }) => {
              if ((data[0] & 240) === 176) cc(data[1], data[2])
            }
          : null
  }
  const update = () => {
    list.replaceChildren(...Array.from(midiAccess.inputs.values(), (p) => new Option(p.name, p.id)))
    list.hidden = !list.length
    notice(list.length ? '' : 'No MIDI inputs detected.')
    attach()
  }
  update()
  list.onchange = attach
  midiAccess.onstatechange = update
})
function sourceData() {
  if ($('source').value === 'wav' && clip)
    return Array.from({ length: clip.numberOfChannels }, (_, i) => clip.getChannelData(i))
  return generate($('source').value, rate())
}
function renderOffline(module, frames, input, profile = active.profile, audition = false) {
  let program = profile === active.profile ? active.image : active.source
  if (audition && repairable()) program = active.source.replace('  jmp loop', '  jnz x, loop')
  const e = new Engine(module).build(program, rate())
  for (const [id, value] of active.values) e.f.control(id, value)
  const output = new Float32Array(frames)
  const right = audition && e.outs > 1 ? new Float32Array(frames) : null
  const pitch = audition && active.regs.find(r => r.type === '.param' && r.name === 'pitch')
  const beat = Math.round(rate() / 2 / 128) * 128
  let block,
    failed = false
  for (let pos = 0; pos < frames; pos += 128) {
    const n = Math.min(frames - pos, 128)
    for (let i = 0; i < e.ins; i++) {
      const src = input[i] || (input.length === 1 ? input[0] : null)
      for (let j = 0; j < n; j++) e.inputs[i][j] = src ? src[(pos + j) % src.length] : 0
    }
    let event = pos ? 6 : 1
    if (pitch && pos % beat === 0) {
      const ratio = [1, 1.5, 2, 1.25][(pos / beat) % 4]
      e.f.control(pitch.id, Math.min(pitch.hi, active.values.get(pitch.id) * ratio))
      event = 1
    }
    const result = e.f.render(n, event, -1)
    output.set(e.outputs[0].subarray(0, n), pos)
    if (right) right.set(e.outputs[1].subarray(0, n), pos)
    if (pos === 0 || result < 0) {
      block = {
        n,
        state: e.snapshot(),
        inputs: e.inputs.slice(0, e.ins).map((ch) => ch.slice(0, n)),
        event,
        outputs: e.outputs.slice(0, e.outs).map((ch) => ch.slice(0, n)),
        failed: result < 0,
        bp: -1,
      }
      if (result < 0) {
        failed = true
        break
      }
    }
  }
  return { block, failed, output, right, e }
}
// A private render of the applied program. Never replace a draft, start a
// microphone or change the execution fault the debugger is meant to show.
let audition
function repairable() {
  return active?.source.startsWith('; Exercise. Inspect x,') && active.source.includes('  jmp loop')
}
function stopAudition() {
  if (audition) {
    audition.pause()
    URL.revokeObjectURL(audition.src)
    audition = null
  }
  $('audition').textContent = '▶ Preview patch'
  $('audition').disabled = !labSound.enabled
}
bind('soundToggle', stopAudition, 'soundchange')
bind('audition', async () => {
  if (audition) return stopAudition()
  if (!labSound.enabled || !active) return
  const input = ['off', 'mic'].includes($('source').value) ? generate('demo', rate()) : sourceData()
  const { output, right, failed } = renderOffline(active.module, rate() * 2, input, active.profile, true)
  if (failed) throw Error('Execution fault. Check the applied patch.')
  if (repairable()) notice('Preview runs the suggested JNZ fix on a copy. Play still demonstrates the fault.')
  const channels = right ? [output, right] : [output]
  for (const channel of channels)
    for (let i = 0; i < 480; i++) channel[channel.length - 1 - i] *= i / 480
  const url = URL.createObjectURL(wav(channels, rate()))
  const player = audition = labSound.media(new Audio(url))
  player.volume = 0.4
  player.onended = () => { if (audition === player) stopAudition() }
  $('audition').textContent = '■ Stop preview'
  try {
    await player.play()
  } catch (e) {
    if (audition !== player) return
    stopAudition()
    throw e
  }
})
function preview() {
  const input = sourceData(),
    res = renderOffline(active.module, 8192, input)
  previewData = [active.ins ? input[0].subarray(0, 8192) : new Float32Array(8192), res.output]
  if (!node) {
    draw()
    meters(active.regs.filter((r) => r.type === '.meter').map((r) => res.e.f.value(r.id)))
  }
  if (!frozen || (!node && !frozen.pinned)) capture(res.block, false)
}
function draw() {
  if (!previewData) return
  let traces = previewData
  if (node && analysers) {
    traces = analysers.map((a) => {
      const data = new Float32Array(a.fftSize)
      a.getFloatTimeDomainData(data)
      return data
    })
  }
  traces = spec ? traces.map(spectrum) : traces.map((x) => (node ? x.subarray(-1024) : x.subarray(0, 1024)))
  paint(
    $('signal'),
    [
      [traces[0], '#ffbf78'],
      [traces[1], '#89edc4'],
    ],
    spec,
    rate(),
  )
  $('mode').textContent =
    (node ? 'LIVE' : 'PREVIEW') +
    '   /   ' +
    (spec ? 'LOG Hz · dBFS' : 'Ch 1  ·  ' + (1024000 / rate()).toFixed(1) + ' ms')
  $('rate').textContent = rate() / 1000 + ' kHz'
}
function display(isSpec) {
  spec = isSpec
  $('scope').classList.toggle('active', !spec)
  $('spectrum').classList.toggle('active', spec)
  draw()
}
bind('scope', () => display(false))
bind('spectrum', () => display(true))
window.addEventListener('resize', () => {
  draw()
  if (debug) showBuffer()
})
let tick = 0
function animate(now) {
  if (node && now - tick > 32) {
    draw()
    tick = now
  }
  if (node) requestAnimationFrame(animate)
}
async function context() {
  if (!ctx) {
    ctx = new AudioContext({ sampleRate: 48000 })
    await ctx.audioWorklet.addModule(new URL('./worklet.js', import.meta.url))
  }
  await ctx.resume()
}
function disconnect() {
  if (source) {
    source.disconnect()
    source.stop?.()
    source = null
  }
  if (mic) {
    mic.getTracks().forEach((t) => t.stop())
    mic = null
  }
}
async function route() {
  disconnect()
  if (!node) return
  const kind = $('source').value
  if (kind === 'mic' && !active.ins) {
    notice('Select an effect with audio inputs to monitor the microphone.')
    return
  }
  if (kind === 'mic') {
    if (!navigator.mediaDevices?.getUserMedia) throw Error('Use HTTPS or localhost for microphone access.')
    const destination = node
    const stream = await navigator.mediaDevices.getUserMedia({
      audio: {
        deviceId: $('device').value ? { exact: $('device').value } : undefined,
        echoCancellation: false,
        autoGainControl: false,
        noiseSuppression: false,
      },
    })
    if (node !== destination || $('source').value !== 'mic') {
      stream.getTracks().forEach((t) => t.stop())
      return
    }
    mic = stream
    source = ctx.createMediaStreamSource(stream)
    const devices = await navigator.mediaDevices.enumerateDevices()
    const menu = $('device'),
      chosen = menu.value
    menu.replaceChildren(
      new Option('Default device', ''),
      ...devices
        .filter((d) => d.kind === 'audioinput')
        .map((d) => new Option(d.label || 'Audio input', d.deviceId)),
    )
    menu.value = chosen
    menu.hidden = false
  } else if (kind !== 'off') {
    source = ctx.createBufferSource()
    if (kind === 'wav' && clip) source.buffer = clip
    else {
      const data = sourceData()
      source.buffer = ctx.createBuffer(data.length, data[0].length, ctx.sampleRate)
      data.forEach((v, i) => source.buffer.copyToChannel(v, i))
    }
    source.loop = true
    source.start()
  }
  if (source && node) {
    source.connect(node)
    if (active.ins) source.connect(analysers[0])
  }
}
async function play() {
  stopAudition()
  if (node) return
  notice()
  await context()
  if (node) return
  const instance = new AudioWorkletNode(ctx, 'dsp-vm', {
    processorOptions: { module: active.module },
    outputChannelCount: [2],
    channelCountMode: 'max',
    channelInterpretation: 'discrete',
  })
  node = instance
  node.onprocessorerror = () => {
    stop()
    notice('Audio processor failed. Restart playback.')
  }
  node.port.onmessage = ({ data }) => {
    if (instance !== node) return
    if (data.kind === 'record') {
      if (!recording) return
      recording.push(data.samples)
      recordFrames += data.samples[0].length
      if (recordFrames >= rate() * 60) finishRecord()
      return
    }
    if (data.rev !== revision) return
    if (data.kind === 'capture') {
      bp = -1
      capture(data, true)
      $('break').textContent = 'Set breakpoint'
      highlight()
    } else if (data.kind === 'monitor') {
      $('stats').textContent = data.steps + ' ops · ' + data.cost + ' work / block'
      meters(data.meters)
    }
  }
  analysers = [ctx.createAnalyser(), ctx.createAnalyser()]
  for (const a of analysers) {
    a.fftSize = 8192
    a.smoothingTimeConstant = 0.5
  }
  node.connect(analysers[1])
  const monitor = ctx.createGain()
  monitor.gain.value = 0.45
  node.connect(monitor).connect(labSound.output(ctx))
  node.monitor = monitor
  postProgram(false)
  if (bp >= 0) send('break', { pc: bp })
  setStatus()
  requestAnimationFrame(animate)
  try {
    await route()
  } catch (e) {
    stop()
    throw e
  }
}
window.addEventListener('pagehide', () => {
  disconnect()
  node?.disconnect()
})
function stop() {
  stopAudition()
  if (recording) finishRecord()
  disconnect()
  if (node) {
    node.port.close()
    node.disconnect()
    node.monitor.disconnect()
    node = null
  }
  analysers = null
  setStatus()
  draw()
}
bind('play', play)
bind('stop', stop)
bind(
  'source',
  async () => {
    $('device').hidden = true
    if ($('source').value === 'wav') {
      disconnect()
      $('audioFile').click()
      return
    }
    if ($('source').value === 'mic') {
      stop()
      notice('Use headphones. Press Play to request microphone access and enable live monitoring.')
      return
    }
    if (node) await route()
    else preview()
  },
  'change',
)
bind('device', route, 'change')
bind(
  'audioFile',
  async () => {
    const file = $('audioFile').files[0]
    if (!file) return
    $('audioFile').value = ''
    await context()
    clip = await ctx.decodeAudioData(await file.arrayBuffer())
    $('source').querySelector('[value=wav]').textContent = 'Loop · ' + file.name
    if (node) await route()
    else preview()
  },
  'change',
)
bind(
  'audioFile',
  () => {
    $('source').value = 'off'
    clip = null
  },
  'cancel',
)
for (const [id, event] of [
  ['attack', 1],
  ['release', 2],
  ['gate', 3],
])
  bind(id, async () => {
    if (!node) {
      if (event === 1) await play()
      else return
    }
    send('event', { event })
  })
function sendMix() {
  send('mix', { mix: $('bypass').ariaPressed === 'true' ? 0 : +$('mix').value })
}
bind('mix', sendMix, 'input')
bind('bypass', () => {
  $('bypass').ariaPressed = String($('bypass').ariaPressed !== 'true')
  sendMix()
})
function finishRecord() {
  send('record', { on: false })
  if (recordFrames) {
    const data = [new Float32Array(recordFrames), new Float32Array(recordFrames)]
    let i = 0
    for (const pair of recording) {
      pair.forEach((ch, j) => data[j].set(ch, i))
      i += pair[0].length
    }
    download('minimidi.wav', wav(data, rate()))
  }
  recording = null
  $('record').classList.remove('on')
  $('record').textContent = '●　Record'
}
bind('record', async () => {
  if (recording) {
    finishRecord()
    return
  }
  if (!node) await play()
  recording = []
  recordFrames = 0
  send('record', { on: true })
  $('record').textContent = '■　Save WAV'
  $('record').classList.add('on')
})
bind('compare', async () => {
  const results = $('results')
  results.textContent = 'Rendering…'
  previewUrl.forEach((url) => URL.revokeObjectURL(url))
  previewUrl = []
  const input = sourceData(),
    outputs = [],
    rev = revision
  for (const mode of ['FLOAT64', 'FLOAT32', 'FIXED32', 'FIXED16']) {
    const module = await moduleFor(mode)
    if (rev !== revision) {
      results.textContent = 'Patch changed. Compare again.'
      return
    }
    const { output, failed } = renderOffline(module, rate(), input, mode)
    if (failed) {
      results.textContent = 'Resolve the execution fault first.'
      return
    }
    outputs.push({ mode, output })
  }
  results.replaceChildren()
  for (const { mode, output } of outputs) {
    let sum = 0
    for (let i = 0; i < output.length; i++) sum += (output[i] - outputs[0].output[i]) ** 2
    const url = URL.createObjectURL(wav([output], rate()))
    previewUrl.push(url)
    const row = document.createElement('div'),
      audio = labSound.media(document.createElement('audio'))
    audio.controls = true
    audio.src = url
    audio.volume = 0.45
    row.append(
      mode +
        ' · ' +
        (sum === 0 ? 'identical' : (10 * Math.log10(sum / output.length)).toFixed(1) + ' dBFS RMS error'),
      audio,
    )
    results.append(row)
  }
})
function capture(data, focus) {
  $('overlay').hidden = $('difference').hidden = true
  frozen = {
    ...data,
    pinned: focus,
    source: active.source,
    image: active.image,
    profile: active.profile,
    rate: rate(),
  }
  $('retest').disabled = false
  captureRev = revision
  debug = new Engine(active.module).build(active.image, frozen.rate)
  const options = active.buffers.map((b) => new Option(b.name, b.id))
  $('bufferSelect').replaceChildren(...options)
  $('index').value = 0
  rewind()
  if (data.failed || data.bp >= 0) {
    debug.f.resume(data.bp)
    inspect(true)
    if (data.failed)
      notice(
        'Runtime fault · ' +
          debug.string(debug.f.fault()) +
          ' at PC ' +
          debug.f.pc() +
          '. ' +
          (active.ins ? 'Dry input bypassed the effect.' : 'Generator muted.'),
      )
  }
  if (focus) $('debug').scrollIntoView({ block: 'nearest' })
}
function rewind(focus = false) {
  debug.restore(frozen.state)
  for (let i = 0; i < debug.ins; i++) debug.inputs[i].set(frozen.inputs[i])
  debug.f.start(frozen.n, frozen.event)
  inspect(focus)
}
function inspectAt(pc) {
  if (captureRev !== revision) {
    if (node) {
      send('break', { pc })
      notice('Waiting for this instruction in the live program.')
      return
    }
    frozen = null
    preview()
  }
  rewind()
  debug.f.resume(pc)
  inspect(true)
}
function inspect(focus) {
  const f = debug.f,
    pc = f.pc(),
    fault = debug.string(f.fault())
  const current = revision === captureRev
  $('position').textContent =
    (current ? '' : 'Earlier patch · ') + f.steps() + ' steps · ' + f.cost() + ' work · stack ' + f.depth()
  const op = pc >= 0 && pc < f.count() ? debug.string(f.opcode(pc)) : ''
  let trace = 'Frame ' + f.frame() + '　'
  if (pc < 0) {
    const identical = frozen.outputs.every((ch, i) =>
      debug.view(16 + i).every((x, j) => Math.max(-1, Math.min(1, x)) === ch[j]),
    )
    trace += 'Block complete · ' + (identical ? 'Replay matches capture' : 'Output differs from capture')
  } else trace += 'PC ' + pc + '　' + op
  if (fault) trace += '　' + fault
  $('trace').textContent = trace
  if (focus && current && pc >= 0 && (!dirty || view !== 'source')) selectLine(lineAt(pc))
  $('step').disabled = $('run').disabled = pc < 0 || !!fault
  const regs = $('registers')
  regs.replaceChildren()
  const mapped = (debug.registerNames ??= new Map(debug.metadata().regs.map((r) => [r.id, r])))
  function row(name, v) {
    const item = document.createElement('div'),
      span = document.createElement('span')
    span.textContent = v
    item.append(name, span)
    regs.append(item)
  }
  for (let i = 0; i < 67; i++) {
    const r = mapped.get(i)
    if (i < 64 && !r && !$('all').checked && f.raw(i) === 0) continue
    const label = i < 64 ? 'R' + i + ' ' + (r?.name || '') : ['X', 'Y', 'OUT'][i - 64]
    row(label, fmt(f.value(i)) + (r?.unit ? ' ' + r.unit : ''))
    regs.lastChild.title = 'Raw low word ' + f.raw(i)
  }
  for (let i = 0; i < 8; i++) {
    const n = f.indirect(i)
    if (n !== 255 || $('all').checked)
      row(
        'I' + i,
        n === 255
          ? '—'
          : n >= 128
            ? 'R' + (n - 128)
            : n >= 16
              ? 'Out ' + (n - 16)
              : n >= 8
                ? 'In ' + (n - 8)
                : 'B' + n,
      )
  }
  showBuffer()
}
function showBuffer() {
  const v = debug.view(+$('bufferSelect').value)
  const i = Math.max(0, Math.min(v.length - 1, Math.floor(+$('index').value)))
  $('index').max = v.length - 1
  $('index').value = i
  $('cell').textContent = fmt(v[i]) + '   ·   ' + v.length + ' samples'
  paint($('buffer'), [[v, '#89edc4']])
}
bind('bufferSelect', showBuffer, 'change')
bind('index', showBuffer, 'change')
bind('all', () => inspect(false), 'change')
bind('capture', () => {
  if (node) {
    bp = -1
    $('break').textContent = 'Set breakpoint'
    send('break', { pc: -1 })
  } else {
    frozen = null
    preview()
    frozen.pinned = true
    $('debug').scrollIntoView({ block: 'nearest' })
  }
})
bind('rewind', () => rewind(true))
bind('step', () => {
  debug.f.step()
  inspect(true)
})
bind('run', () => {
  const f = debug.f
  if (f.pc() === bp) f.step()
  f.resume(revision === captureRev ? bp : -1)
  inspect(true)
})
bind('break', () => {
  if (bp >= 0) {
    bp = -1
    send('break', { pc: -2 })
    $('break').textContent = 'Set breakpoint'
    highlight()
    notice()
    return
  }
  if (dirty && view === 'source')
    throw Error('Apply your draft first or select an instruction in Disassembly or Hex.')
  const pc = selectedPC()
  if (pc < 0) throw Error('Click an instruction in the editor first.')
  bp = pc
  highlight()
  $('break').textContent = 'Clear PC ' + pc
  notice()
  if (node) send('break', { pc })
  else inspectAt(pc)
})
bind('retest', async () => {
  if (frozen.profile !== active.profile)
    throw Error('Use the captured numeric profile to compare the same starting state.')
  const trial = new Engine(active.module).build(frozen.source, frozen.rate)
  if (trial.ins !== active.ins || trial.outs !== active.outs) throw Error('Channel layouts must match.')
  trial.restore(frozen.state)
  if (frozen.source !== active.source) trial.build(active.image, frozen.rate, true)
  for (const [id, value] of active.values) trial.f.control(id, value)
  frozen.inputs.forEach((ch, i) => trial.inputs[i].set(ch))
  if (trial.f.render(frozen.n, frozen.event, -1) < 0) throw Error(trial.string(trial.f.fault()))
  if (!trial.outs) throw Error('This program has no audio outputs. Use Studio to trace MIDI.')
  let peak = 0
  frozen.outputs.forEach((ch, i) =>
    ch.forEach((x, j) => (peak = Math.max(peak, Math.abs(x - trial.outputs[i][j])))),
  )
  $('difference').hidden = false
  $('difference').textContent =
    'Capture vs active patch · maximum absolute difference ' + fmt(peak) + ' over ' + frozen.n + ' frames'
  $('overlay').hidden = false
  paint($('overlay'), [
    [frozen.outputs[0], '#ffbf78'],
    [trial.outputs[0].subarray(0, frozen.n), '#89edc4'],
  ])
})
function serializeCapture() {
  return {
    source: frozen.source,
    profile: frozen.profile,
    rate: frozen.rate,
    n: frozen.n,
    event: frozen.event,
    bp: frozen.bp,
    failed: frozen.failed,
    state: Array.from(frozen.state),
    inputs: frozen.inputs.map((x) => Array.from(x)),
    outputs: frozen.outputs.map((x) => Array.from(x)),
    steps: debug.f.steps(),
  }
}
bind(
  'save',
  () => {
    const kind = $('save').value
    $('save').value = ''
    if (kind === 'dvm') download('patch.dvm', new Blob([active.image]))
    if (kind === 'dsp') download('patch.dsp', new Blob([draft], { type: 'text/plain' }))
    if (kind === 'json') {
      const session = {
        version: 1,
        draft,
        source: active.source,
        profile: active.profile,
        values: [...active.values],
        capture: serializeCapture(),
        mix: +$('mix').value,
        bypass: $('bypass').ariaPressed === 'true',
        input: $('source').value,
      }
      download('session.json', new Blob([JSON.stringify(session)], { type: 'application/json' }))
    }
  },
  'change',
)
async function loadSession(s) {
  const c = s.capture
  if (
    s.version !== 1 ||
    typeof s.source !== 'string' ||
    typeof s.draft !== 'string' ||
    s.draft.length > 1048576 ||
    typeof c?.source !== 'string' ||
    !Number.isInteger(c.n) ||
    c.n < 1 ||
    c.n > 256 ||
    !Number.isInteger(c.steps) ||
    c.steps < 0 ||
    c.steps > 134000 ||
    !Array.isArray(c.state) ||
    !Number.isInteger(c.rate) ||
    c.rate < 8000 ||
    c.rate > 384000 ||
    ![1, 2, 3, 6].includes(c.event)
  )
    throw Error('Invalid session')
  const module = await moduleFor(c.profile),
    engine = new Engine(module).build(c.source, c.rate)
  if (
    ![c.inputs, c.outputs].every(
      (channels, k) =>
        Array.isArray(channels) &&
        channels.length === (k ? engine.outs : engine.ins) &&
        channels.every((a) => Array.isArray(a) && a.length === c.n && a.every(Number.isFinite)),
    )
  )
    throw Error('Invalid session channels')
  c.inputs = c.inputs.map((a) => Float32Array.from(a))
  c.outputs = c.outputs.map((a) => Float32Array.from(a))
  c.state = Uint8Array.from(c.state)
  engine.restore(c.state)
  const main = new Engine(await moduleFor(s.profile)).build(s.source, rate())
  if (
    !Array.isArray(s.values) ||
    s.values.length > 64 ||
    !s.values.every(
      (row) =>
        Array.isArray(row) &&
        Number.isInteger(row[0]) &&
        row[0] >= 0 &&
        row[0] < 64 &&
        Number.isFinite(row[1]) &&
        main.f.control(...row),
    )
  )
    throw Error('Invalid controls')
  stop()
  $('source').value = ['tone', 'demo', 'off'].includes(s.input) ? s.input : 'off'
  await apply(s.source, false, s.profile)
  for (const [id, value] of s.values) active.values.set(id, value)
  controls()
  $('mix').value = s.mix
  $('bypass').ariaPressed = String(!!s.bypass)
  preview()
  draft = s.draft
  dirty = draft !== active.source
  tab('source', -1)
  frozen = c
  frozen.pinned = true
  debug = engine
  captureRev = c.source === s.source && c.profile === s.profile ? revision : -1
  $('bufferSelect').replaceChildren(...engine.metadata().buffers.map((b) => new Option(b.name, b.id)))
  rewind()
  while (debug.f.steps() < c.steps && debug.f.step()) {}
  inspect(true)
  notice('Session restored. Microphone and file inputs stay disconnected until selected.')
}
bind('open', () => $('file').click())
bind(
  'file',
  async () => {
    const file = $('file').files[0]
    if (!file) return
    $('file').value = ''
    if (file.size > 8 * 1024 * 1024) throw Error('File too large')
    if (dirty && !confirm('Replace your draft?')) return
    if (file.name.endsWith('.json')) await loadSession(JSON.parse(await file.text()))
    else if (file.name.endsWith('.dvm')) {
      const data = new Uint8Array(await file.arrayBuffer())
      const profile = { 32: 'FLOAT32', 64: 'FLOAT64', 144: 'FIXED16', 160: 'FIXED32' }[data[4]]
      await apply(data, false, profile)
    } else await apply(await file.text(), false)
    $('patch').value = ''
  },
  'change',
)
const example = new URLSearchParams(location.search).get('patch')
if (example && Array.from($('patch').options).some((o) => o.value === example)) $('patch').value = example
// Don't let slow requests overwrite edits made during the initial page load.
choose().catch(report).finally(() => { document.querySelector('main').inert = false })
