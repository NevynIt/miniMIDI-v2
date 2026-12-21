import { instantiate, configure, Renderer } from './engine.js'
import { scene, names, tones, fxTypes, validate } from './rig.js'
const $ = (id) => document.getElementById(id)
const all = (q) => document.querySelectorAll(q)
if (location.protocol !== 'file:') {
  $('night-ferry').hidden = false
  $('unison').hidden = false
  $('mini-unison').hidden = false
  $('release').hidden = false
  $('mini-release').hidden = false
  $('first-keys').hidden = false
}
const paths = {
  play: 'M6 4v16l13-8z',
  stop: 'M5 5h14v14H5z',
  panic: 'M12 3 2 20h20z M12 9v4m0 3v.2',
  resume: 'M5 12a7 7 0 1 0 2-5L4 10M4 5v5h5',
  reset: 'M4 10a8 8 0 1 1 1 7M4 4v6h6',
  undo: 'M9 5 4 10l5 5M4 10h10q7 0 6 9',
  open: 'M3 19V5h7l3 3h7v3M3 19l3-8h16l-3 8z',
  save: 'M12 3v12m-5-5 5 5 5-5M4 16v4h16v-4',
  midi: 'M12 3a9 9 0 1 0 .1 0M6.5 12v.2M9 8v.2m3-2v.2M15 8v.2M17.5 12v.2M12 18v2',
  audio: 'M2 12h3M8 6v12M12 3v18M16 8v8M20 11v2',
  keys: 'M2 5h20v14H2zM7 5v7m5-7v7m5-7v7M9 12v7m6-7v7',
  steps: 'M3 5h4v5H3zM10 5h4v5h-4zM17 5h4v5h-4zM3 14h4v5H3zM10 14h4v5h-4zM17 14h4v5h-4z',
  knob: 'M12 4a8 8 0 1 0 .1 0M12 12l3-4',
  board: 'M5 4h14v16H5zM2 8h3m-3 4h3m-3 4h3m14-8h3m-3 4h3m-3 4h3M9 9h6v6H9z',
  loop: 'M18 7H7q-4 0-4 4v2m3 4h11q4 0 4-4v-2M15 4l3 3-3 3M9 14l-3 3 3 3',
  mic: 'M9 6a3 3 0 0 1 6 0v5a3 3 0 0 1-6 0zM5 11a7 7 0 0 0 14 0m-7 7v3',
  volume: 'M3 9h4l5-4v14l-5-4H3zM16 9q3 3 0 6m3-9q6 6 0 12',
  up: 'M6 14l6-6 6 6',
  down: 'M6 9l6 6 6-6',
  del: 'M6 6l12 12M6 18 18 6',
  power: 'M12 3v8M7 6a8 8 0 1 0 10 0',
  arrow: 'M4 12h16m-6-6 6 6-6 6',
}
function icon(key, size = 17) {
  const fill = ['play', 'stop'].includes(key) ? 'currentColor' : 'none'
  return `<svg width="${size}" height="${size}" aria-hidden="true" viewBox="0 0 24 24" fill="${fill}" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="${paths[key]}"/></svg>`
}
const opt = (value, name, selected = false) =>
  `<option value="${value}" ${selected ? 'selected' : ''}>${name}</option>`
const buttons = (q, key, val) =>
  all(q).forEach((b) => b.setAttribute('aria-pressed', String(b.dataset[key] === val)))
const midiNote = (n) =>
  n < 0
    ? '–'
    : ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'][n % 12] +
      (Math.floor(n / 12) - 1)
let timer
function tell(msg, err = false) {
  $('notice').hidden = false
  $('notice').textContent = msg
  $('notice').className = err ? 'error' : ''
  clearTimeout(timer)
  timer = setTimeout(() => ($('notice').hidden = true), err ? 5000 : 2300)
}
const module = await WebAssembly.compile(
  window.patchBinary || (await (await fetch('./patchbay.wasm')).arrayBuffer()),
)
const x = instantiate(module),
  decoder = new TextDecoder()
const jacks = Array.from({ length: x.pb_count() }, (_, i) => {
  const ptr = x.pb_name(i),
    mem = new Uint8Array(x.memory.buffer)
  return decoder.decode(mem.subarray(ptr, mem.indexOf(0, ptr)))
})
const types = jacks.map((_, i) => x.pb_port(i))
// Group stereo destinations and keep deliberate Returns at the edge.
const ordered = [
  [0, 1, 2, 3, 4, 5, 7],
  [8, 9, 10, 11, 12, 13, 6],
  [14, 15, 16, 17, 18, 19, 20, 21, 31, 32, 23],
  [24, 25, 26, 27, 29, 30, 28, 22],
]
const ports = (k) => ordered[k]
function portOptions(values, selected) {
  return values.map((p) => opt(p, jacks[p], p === selected)).join('')
}
let clip,
  audio,
  sender,
  booting,
  active = false,
  playing = false,
  locked = false,
  recording = false,
  replaying = false,
  pedal = false
let peak = new Float32Array(jacks.length),
  log = [],
  nTake = 0,
  step = -1
let draftEngine
let state = scene(),
  batch = null,
  undo = [],
  mode = 0,
  selected = 0,
  view = 'pads',
  slotMode = false,
  origin
const current = () => batch || state
const available = (k) => (slotMode && k === 2 ? [...new Set(current().slots)] : ports(k))
function send(data) {
  sender?.(data)
}
async function boot() {
  if (sender) {
    if (audio.state === 'suspended') await audio.resume()
    return
  }
  if (!booting)
    booting = (async () => {
      audio = new AudioContext({ sampleRate: 48000, latencyHint: 'interactive' })
      await audio.resume()
      let node
      try {
        if (!audio.audioWorklet) throw Error('Missing worklet')
        await audio.audioWorklet.addModule(window.patchProcessor || './processor.js')
        node = new AudioWorkletNode(audio, 'patchbay', {
          numberOfInputs: 0,
          numberOfOutputs: 1,
          outputChannelCount: [2],
          processorOptions: { module },
        })
        node.port.onmessage = (e) => report(e.data)
        node.onprocessorerror = () => tell('Audio thread stopped. Reload the page.', true)
        sender = (data) => node.port.postMessage(data)
      } catch (e) {
        // Plain HTTP on a LAN may not have AudioWorklet. Keep the same WASM renderer.
        const rig = new Renderer(module, report)
        node = audio.createScriptProcessor(1024, 0, 2)
        node.onaudioprocess = (e) => {
          const a = e.outputBuffer
          for (let at = 0; at < a.length; at += 128)
            rig.process(a.getChannelData(0), a.getChannelData(1), at)
        }
        sender = (data) => rig.receive(data)
        tell('Running on the main thread. Use HTTPS or localhost for lower latency.')
      }
      send({ config: state, listen: +$('listen').value, volume: +$('volume').value / 100 })
      if (locked) send({ cmd: [18] })
      node.connect(audio.destination)
      active = true
      $('engine').classList.add('live')
      $('enable').classList.add('on')
      $('enable').textContent = 'Live'
      $('enable').disabled = true
      status()
    })()
  try {
    await booting
  } catch (e) {
    booting = null
    tell(e.message, true)
    throw e
  }
}
let epoch = 0
async function command(...cmd) {
  if (locked) return
  const now = epoch
  await boot()
  if (!locked && now === epoch) send({ cmd })
}
function status() {
  $('status').textContent = locked ? 'Silenced' : active ? '48 kHz · Live' : 'WASM ready'
  $('play').classList.toggle('on', playing)
  $('play').innerHTML =
    icon(playing ? 'stop' : 'play', 16) + (playing ? 'Stop pattern' : 'Play pattern')
  $('rec').classList.toggle('on', recording)
  $('rec').textContent = recording ? 'End take' : 'Record'
  $('replay').classList.toggle('on', replaying)
  $('replay').textContent = replaying ? 'Stop take' : 'Replay'
  $('takeCount').textContent = nTake + ' event' + (nTake === 1 ? '' : 's')
  $('panic').classList.toggle('on', locked)
  $('panic').innerHTML = icon(locked ? 'resume' : 'panic') + (locked ? 'Resume' : 'Panic')
  for (const p of ['play', 'rec', 'sustain', 'remote', 'probe']) $(p).disabled = locked
  $('replay').disabled = locked || !nTake
}
function panic(to = true, localOnly = false) {
  epoch++
  locked = to
  releaseAll()
  send({ cmd: [to ? (localOnly ? 18 : 2) : 3] })
  if (to) {
    playing = recording = replaying = pedal = false
    $('sustain').setAttribute('aria-pressed', 'false')
    peak.fill(0)
    draw()
  }
  status()
}
function draw(wave) {
  const el = $('scope'),
    ctx = el.getContext('2d')
  ctx.clearRect(0, 0, 660, 134)
  for (let channel = 0; channel < 2; channel++) {
    ctx.strokeStyle = channel ? '#6de0c1' : '#f3a77a'
    ctx.lineWidth = 2.3
    ctx.beginPath()
    for (let i = 0; i < 256; i++) {
      const value = wave ? wave[channel * 256 + i] : 0
      ctx.lineTo((i * 660) / 255, 34 + channel * 66 - Math.min(1, Math.max(-1, value * 2.7)) * 29)
    }
    ctx.stroke()
    const p = +['24', '26', '29'][+$('listen').value] + channel
    const meter = $(channel ? 'peakR' : 'peakL')
    meter.style.width = Math.min(100, peak[p] * 165) + '%'
    meter.style.background = peak[p] > 1 ? 'var(--red)' : 'var(--mint)'
  }
}
function report({ error, stats, wave, events }) {
  if (error) {
    tell(error, true)
    return
  }
  if (!!stats[10] !== locked) return
  if (stats[8] !== nTake || recording !== !!stats[7] || replaying !== !!stats[9]) {
    nTake = stats[8]
    recording = !!stats[7]
    replaying = !!stats[9]
    status()
  }
  if (step !== stats[6]) {
    step = stats[6]
    all('#pattern label').forEach((el, i) => el.classList.toggle('now', i === step))
  }
  peak = stats.subarray(16, 16 + jacks.length)
  draw(wave)
  all('[data-meter]').forEach((el) => el.classList.toggle('lit', peak[el.dataset.meter] > 0.015))
  all('.pad[aria-pressed=true]:not(.pending)').forEach((el) =>
    el.classList.toggle('hot', peak[el.dataset.a] > 0.015),
  )
  const lost = stats[2]
  $('info').textContent = `${stats[11]} frames · ${stats[3]}/32 peak · ${lost} dropped`
  $('received').textContent = `Pico B inbox · ${stats[16 + jacks.length + 13]} events`
  if (events) {
    for (let i = 0; i < events.length; i += 6) log.push(Array.from(events.subarray(i, i + 6)))
    if (log.length > 2048) log = log.slice(-2048)
  }
  if ($('trace').open) {
    $('stats').textContent =
      `${stats[0]} ticks · ${stats[4]} edits · ${stats[12]} copies · ${stats[13]} merges · ${stats[15]} offset clamps · ${stats[16 + 2 * jacks.length]} external silence requests`
    if (events) trace()
  }
}

function persist() {
  try {
    localStorage.setItem('mini-patch-1', JSON.stringify(state))
  } catch {}
}
function commit(next, remember = true) {
  validate(next, types)
  configure(x, next)
  x.pb_render(128)
  if (remember) {
    undo.push(state)
    if (undo.length > 48) undo.shift()
  }
  state = next
  send({ config: state })
  persist()
  $('undo').disabled = !undo.length
}
const clone = (obj) => JSON.parse(JSON.stringify(obj))
function mutate(fn, redraw = true, remember = true) {
  const next = clone(current())
  fn(next)
  try {
    if (batch) {
      validate(next, types)
      configure(draftEngine, next)
      batch = next
    } else commit(next, remember)
    if (redraw) refresh()
    return true
  } catch (e) {
    tell(e.message, true)
    return false
  }
}
function connect(a, b, previous = -1) {
  return mutate((s) => {
    const i = s.routes.findIndex(([f, t]) => f === a && t === (previous < 0 ? b : previous))
    if (i < 0) s.routes.push([a, b])
    else if (previous >= 0) s.routes[i][1] = b
    else s.routes.splice(i, 1)
  })
}
function batchChange(apply) {
  if (batch) {
    if (apply) {
      try {
        commit(batch)
      } catch (e) {
        tell(e.message, true)
        return
      }
    }
    batch = null
    draftEngine = null
  } else {
    batch = clone(state)
    // Preview edits on a detached copy so cancellation cannot change live delay priorities.
    draftEngine = instantiate(module)
    configure(draftEngine, state)
    draftEngine.pb_render(128)
  }
  refresh()
}
function sound(v, port) {
  mode = v
  selected = port ?? (mode ? 14 : 0)
  document.body.classList.toggle('sound', mode === 2)
  $('midi').setAttribute('aria-pressed', mode === 0)
  $('audio').setAttribute('aria-pressed', mode === 2)
  refresh()
}
function routeType(r) {
  if (!r) return 0
  return (batch ? draftEngine : x).pb_state(r[0], r[1], r[2] || 0)
}
function changePort(p) {
  selected = p
  for (const el of all('.port')) el.classList.toggle('selected', +el.dataset.p === p)
  inspect()
}
const symbol = (p) =>
  ['keys', 'steps', 'knob', 'board', 'play', 'audio', 'loop', 'loop'][p] ||
  { 20: 'mic', 23: 'loop' }[p] ||
  'audio'
function jack(p, vertical) {
  const offline = current().absent.includes(p)
  const slot = slotMode && !vertical && mode === 2 ? 'S' + (current().slots.indexOf(p) + 1) + ' · ' : ''
  return `<button data-p="${p}" class="port ${vertical ? 'vert' : 'horiz'} ${p === selected ? 'selected' : ''} ${offline ? 'offline' : ''}" title="${jacks[p]} · ${vertical ? 'sink' : 'source'} effects">
 ${vertical ? '' : icon(symbol(p), 17)}${slot}${jacks[p]}<i class="led" data-meter="${p}"></i></button>`
}
const dir = (r) => (r[2] ? 'Original' : 'Chain')
const states = ['Off', 'Active', '+1 tick', 'Pending']
function pads() {
  const s = current(),
    sinks = ports(mode + 1),
    sources = available(mode)
  let html = `<div class="grid" style="--cols:${sinks.length}"><span class="corner">Sinks →<br>Sources ↓</span>`
  html += sinks.map((p) => jack(p, true)).join('')
  for (const a of sources) {
    html += jack(a, false)
    for (const b of sinks) {
      const r = s.routes.find(([i, j]) => i === a && j === b)
      const type = routeType(r)
      const tag =
        type === 3 ? '···' : type === 2 ? '+1' : r?.[2] ? 'Dry' : r && [7, 23].includes(a) ? 'R +1' : ''
      const title = jacks[a] + ' → ' + jacks[b]
      html += `<button data-a="${a}" data-b="${b}" class="pad ${type === 3 ? 'pending' : type === 2 ? 'delay' : ''} ${tag ? 'tag' : ''}" aria-label="${title}" title="${title} · ${r ? states[type] + ' · ' + dir(r) : 'Off'}" aria-pressed="${!!r}">${tag}</button>`
    }
  }
  $('board').innerHTML = html + '</div>'
  all('.port').forEach((el) => (el.onclick = () => changePort(+el.dataset.p)))
  all('.pad').forEach((el) => {
    const a = +el.dataset.a,
      b = +el.dataset.b
    el.onclick = () => {
      const focused = el.matches(':focus-visible')
      if (!connect(a, b)) el.classList.add('failed')
      if (focused) document.querySelector(`[data-a="${a}"][data-b="${b}"]`)?.focus()
    }
    for (const name of ['pointerenter', 'pointerleave'])
      el.addEventListener(name, () => {
        for (const id of [a, b])
          document
            .querySelector(`.port[data-p="${id}"]`)
            ?.classList.toggle('hot', name === 'pointerenter')
      })
  })
}
function diagram() {
  const sources = available(mode),
    sinks = ports(mode + 1),
    height = Math.max(sources.length, sinks.length) * 42
  const board = $('board')
  board.innerHTML = `<div class="row">Drag a source to a sink, or select each in turn. Repeat to disconnect.</div>
 <div class="wiremap" style="height:${height}px"><svg aria-hidden="true"></svg></div>`
  const map = board.querySelector('.wiremap')
  let from = null
  for (const [side, list] of [
    ['left', sources],
    ['right', sinks],
  ])
    list.forEach((p, i) => {
      const el = document.createElement('button')
      el.textContent = jacks[p]
      el.style[side] = '0'
      el.style.top = i * 42 + 'px'
      el.dataset.p = p
      if (side === 'left') {
        el.draggable = true
        el.ondragstart = (e) => {
          from = p
          e.dataTransfer.setData('text/plain', jacks[p])
        }
        el.onclick = () => {
          map.querySelector('.chosen')?.classList.remove('chosen')
          el.classList.add('chosen')
          from = p
          changePort(p)
        }
      } else {
        el.ondragover = (e) => {
          e.preventDefault()
          el.classList.add('overport')
        }
        el.ondragleave = () => el.classList.remove('overport')
        el.ondrop = el.onclick = (e) => {
          e.preventDefault()
          if (from !== null) connect(from, p)
          else changePort(p)
          from = null
        }
      }
      map.append(el)
    })
  function lines() {
    const w = map.clientWidth
    if (!w) return
    map.querySelector('svg').innerHTML = current()
      .routes.map((r) => {
        const a = sources.indexOf(r[0]),
          b = sinks.indexOf(r[1])
        if (a < 0 || b < 0) return ''
        const type = routeType(r),
          y = a * 42 + 17,
          z = b * 42 + 17
        return `<path class="${type === 2 ? 'delay' : type === 3 ? 'pending' : ''}" d="M130 ${y} C${w / 2} ${y} ${w / 2} ${z} ${w - 130} ${z}"/>`
      })
      .join('')
  }
  lines()
  origin = new ResizeObserver(lines)
  origin.observe(map)
}
function list() {
  const sources = available(mode),
    sinks = ports(mode + 1)
  const routes = current().routes.filter((r) => sources.includes(r[0]))
  let html = `<div class="row"><select aria-label="Source" id="from">${portOptions(sources)}</select>${icon('arrow')}<select id="to" aria-label="Destination">${portOptions(sinks)}</select><button id="wire">+ Connect</button></div>`
  routes.forEach((r, i) => {
    const t = routeType(r)
    html += `<div class="route"><button data-source="${r[0]}">${jacks[r[0]]}${r[2] ? ' · Dry' : ''}</button>${icon('arrow')}
  <select data-to="${i}" aria-label="Destination of ${jacks[r[0]]}">${portOptions(sinks, r[1])}</select>
  <span class="${t === 1 ? 'active' : ''}">${states[t]}</span><button class="compact" data-cut="${i}" aria-label="Disconnect">${icon('del')}</button></div>`
  })
  $('board').innerHTML = html
  $('wire').onclick = () => {
    const a = +$('from').value,
      b = +$('to').value
    if (routes.some((r) => r[0] === a && r[1] === b)) tell('Already connected')
    else connect(a, b)
  }
  all('[data-source]').forEach((el) => (el.onclick = () => changePort(+el.dataset.source)))
  all('[data-to]').forEach(
    (el) =>
      (el.onchange = () => {
        const [a, b] = routes[el.dataset.to]
        if (!connect(a, +el.value, b)) el.value = b
      }),
  )
  all('[data-cut]').forEach(
    (el) =>
      (el.onclick = () => {
        const [a, b] = routes[el.dataset.cut]
        connect(a, b)
      }),
  )
}
function board() {
  origin?.disconnect()
  const s = current()

  buttons('#views button', 'view', view)
  if (view === 'pads') pads()
  if (view === 'diagram') diagram()
  if (view === 'list') list()
  const visible = s.routes.filter((r) => available(mode).includes(r[0])),
    pending = s.routes.filter((r) => routeType(r) === 3).length
  const delayed = s.routes.filter((r) => routeType(r) === 2).length
  $('links').textContent = visible.length + ' cables' + (batch ? ' · draft' : '')
  $('issues').textContent = [delayed && delayed + ' delayed', pending && pending + ' pending']
    .filter(Boolean)
    .join(' · ')
  $('batch').textContent = batch ? 'Cancel' : 'Edit together'
  $('apply').hidden = !batch
  $('undo').disabled = !!batch || !undo.length
}

function slide(el, update) {
  let started = false
  el.oninput = () => {
    if (mutate((s) => update(s, +el.value), false, !started)) started = true
  }
  el.onchange = () => {
    started = false
  }
}
function effectText(type, v) {
  const unit = fxTypes[type][5]
  return (unit === '%' ? Math.round(v * 100) : v) + unit
}
function inspect() {
  const p = selected,
    s = current(),
    sink = types[p] % 2,
    fx = s.fx[p] || []
  $('role').textContent = sink ? 'Sink · in' : 'Source · out'
  $('port').innerHTML =
    `<optgroup label="Sources">${portOptions(ports(mode), p)}</optgroup><optgroup label="Sinks">${portOptions(ports(mode + 1), p)}</optgroup>`
  $('part').innerHTML = sink ? 'After incoming cables merge' : 'Before the signal splits'
  if ([8, 9, 14, 15].includes(p)) {
    const id = p % 2
    $('part').innerHTML +=
      `<label class="line">Instrument<select id="tone">${tones.map((name, i) => opt(i, name, s.tones[id] === i)).join('')}</select></label>`
    $('tone').onchange = (e) => mutate((s) => (s.tones[id] = +e.target.value))
  }
  if (p === 12)
    $('part').innerHTML +=
      `<label class="line">Connected<input type="checkbox" id="online" ${s.absent.includes(12) ? '' : 'checked'}></label>`
  if (p === 12) $('online').onchange = (e) => online(12, e.target.checked)
  if ([6, 7, 22, 23].includes(p)) $('part').innerHTML += ' · Return carries one tick of delay'
  if (p === 13) $('part').innerHTML += ' · Sent to the simulated Pico B inbox'
  if (p === 11) $('part').innerHTML += ' · Record captures only these arrivals'
  $('chain').innerHTML = fx
    .map(({ t, v, off }, i) => {
      const [name, min, max, step] = fxTypes[t]
      const control = (op, title, disabled = false) =>
        `<button aria-label="${title} ${name}" title="${title}" data-op="${op}" ${disabled ? 'disabled' : ''}>${icon(op, 15)}</button>`
      return `<div class="fx ${off ? 'bypass' : ''}"><div class="line">${control('power', off ? 'Enable' : 'Bypass')}<b>${name}</b>
  <span class="gap"></span>${control('up', 'Move up', i === 0)}${control('down', 'Move down', i === fx.length - 1)}${control('del', 'Remove')}</div>
  ${min === undefined ? '' : `<div class="line param"><input type="range" min="${min}" max="${max}" step="${step}" value="${v}" aria-label="${name}"><output>${effectText(t, v)}</output></div>`}</div>`
    })
    .join('')
  all('.fx').forEach((el, i) => {
    const slider = el.querySelector('input')
    if (slider)
      slide(slider, (s, v) => {
        s.fx[p][i].v = v
        el.querySelector('output').textContent = effectText(fx[i].t, v)
      })
    el.querySelectorAll('button').forEach(
      (b) =>
        (b.onclick = () =>
          mutate((s) => {
            const f = s.fx[p],
              op = b.dataset.op
            if (op === 'power') f[i].off = !f[i].off
            else {
              const [item] = f.splice(i, 1)
              if (op !== 'del') f.splice(i + (op === 'up' ? -1 : 1), 0, item)
            }
          })),
    )
  })
  $('add').innerHTML =
    opt('', fx.length === 4 ? '4 / 4 effects' : '+ Add effect') +
    fxTypes.map(([name], i) => (i < 5 === (mode === 0) ? opt(i, name) : '')).join('')
  $('add').disabled = fx.length >= 4
  $('add').onchange = (e) => {
    if (e.target.value === '') return
    const t = +e.target.value
    mutate((s) => {
      const f = (s.fx[p] ??= [])
      const slot = [0, 1, 2, 3].find((i) => !f.some((q) => q.slot === i))
      f.push({ slot, t, v: fxTypes[t][4] ?? 0 })
    })
  }
  const links = s.routes.filter((r) => r[sink] === p)
  $('cables').innerHTML =
    `<div class="over">${sink ? 'From' : 'To'} · ${links.length}</div>` +
    (links
      .map((r, i) => {
        const other = r[1 - sink],
          type = routeType(r)
        return `<div class="line"><button class="compact" data-jump="${other}">${jacks[other]}</button>
    <span class="gap"></span>${type > 1 ? states[type] : ''}
    <button class="${r[2] ? 'raw' : ''}" title="Toggle the original source before its effects" data-tap="${i}">${r[2] ? 'Dry' : 'FX'}</button>
    <button data-unplug="${i}" class="compact" aria-label="Cut ${jacks[other]}">${icon('del', 13)}</button></div>`
      })
      .join('') || '<p class="empty">Tap a pad to connect.</p>')
  all('[data-jump]').forEach((el) => (el.onclick = () => changePort(+el.dataset.jump)))
  all('[data-tap]').forEach(
    (el) =>
      (el.onclick = () =>
        mutate((d) => {
          const r = d.routes[s.routes.indexOf(links[el.dataset.tap])]
          r[2] = r[2] ? 0 : 1
        })),
  )
  all('[data-unplug]').forEach(
    (el) =>
      (el.onclick = () => {
        const [a, b] = links[el.dataset.unplug]
        connect(a, b)
      }),
  )
}
function online(p, yes) {
  mutate((s) => {
    const ids = p === 13 ? [3, 13] : [p]
    s.absent = s.absent.filter((v) => !ids.includes(v))
    if (!yes) s.absent.push(...ids)
  })
}
function refresh() {
  board()
  inspect()
  const s = current()
  $('scene').value = s.scene
  $('bpm').value = s.bpm
  $('tick').value = s.tick
  $('stereo').value = +s.stereo
  $('snare').value = s.snare
  $('snareAmt').textContent = s.snare + '%'
  $('slots').textContent = slotMode ? 'Show all sources' : 'Show only slots'
  $('slots').classList.toggle('on', slotMode)
  $('ext').value = s.absent.includes(12) ? (s.other ? 2 : 1) : 0
  $('tdm').checked = !s.absent.includes(13)
  s.slots.forEach((v, i) => ($('slot' + (i + 1)).value = v))
  all('#pattern select').forEach((el, i) => (el.value = s.steps[i]))
  $('kitports').innerHTML = [16, 17, 18, 19]
    .map(
      (p) =>
        `<button data-kit="${p}">${jacks[p]}<span>${
          s.routes
            .filter((r) => r[0] === p)
            .map((r) => jacks[r[1]])
            .join(' + ') || 'Unpatched'
        }</span></button>`,
    )
    .join('')
  all('[data-kit]').forEach(
    (el) =>
      (el.onclick = () => {
        slotMode = false
        sound(2, +el.dataset.kit)
      }),
  )
}

const keyboard = 'awsedftgyhujkolp;'.split('')
const held = new Map()
function press(id, n) {
  if (locked || held.has(id)) return
  if (![...held.values()].includes(n)) command(0, n, 101)
  held.set(id, n)
  $('note' + n).classList.add('down')
}
function release(id) {
  const n = held.get(id)
  if (n === undefined) return
  held.delete(id)
  if (![...held.values()].includes(n)) {
    command(0, n, 0)
    $('note' + n).classList.remove('down')
  }
}
function releaseAll() {
  for (const id of held.keys()) release(id)
}
function piano() {
  let white = 0
  for (let n = 60; n <= 84; n++) {
    const label = midiNote(n),
      black = label.includes('♯')
    const k = document.createElement('button')
    k.id = 'note' + n
    k.title = label
    k.setAttribute('aria-label', label)
    k.textContent = (keyboard[n - 60] || '').toUpperCase()
    if (black) {
      k.className = 'sharp'
      k.style.left = (100 * white) / 15 + '%'
      k.style.transform = 'translateX(-50%)'
    } else {
      white++
      if (n % 12 === 0) k.innerHTML += '<small>' + label + '</small>'
    }
    k.onpointerdown = (e) => {
      if (e.button) return
      k.setPointerCapture(e.pointerId)
      press(e.pointerId, n)
    }
    k.onpointerup = k.onpointercancel = k.onlostpointercapture = (e) => release(e.pointerId)
    k.onclick = (e) => {
      if (e.detail === 0) {
        press('enter', n)
        setTimeout(() => release('enter'), 200)
      }
    }
    $('piano').append(k)
  }
  window.addEventListener('keydown', (e) => {
    if (e.repeat || e.ctrlKey || e.altKey || e.metaKey) return
    if (e.key === 'Escape') {
      panic()
      return
    }
    if (e.target.matches('input,select,textarea')) return
    const i = keyboard.indexOf(e.key.toLowerCase())
    if (i >= 0) {
      press(e.code, 60 + i)
      e.preventDefault()
    }
  })
  window.addEventListener('keyup', (e) => release(e.code))
  window.addEventListener('blur', releaseAll)
  document.addEventListener('visibilitychange', () => {
    if (document.hidden) releaseAll()
  })
}
function trace() {
  const f = +$('filter').value
  const rows = log
    .filter((r) => f === -1 || r[1] === f)
    .slice(-70)
    .sort((a, b) => a[0] - b[0])
  const start = rows[0]?.[0] ?? 0
  $('journal').innerHTML = rows.length
    ? `<table><thead><tr><th>Frame</th><th>Δ</th><th>Port</th><th>Message</th><th>Value</th><th>Ch</th><th>Origin</th></tr></thead><tbody>` +
      rows
        .map(([time, p, status, a, b, tag]) => {
          const op = status >> 4
          const desc = op === 11 ? 'CC' + a : (op === 9 && b ? 'On ' : 'Off ') + midiNote(a)
          return `<tr><td>${time}</td><td>+${time - start}</td><td>${jacks[p]}</td><td>${desc}</td><td>${b}</td><td>${1 + (status & 15)}</td><td>${jacks[tag & 255] || '–'}</td></tr>`
        })
        .join('') +
      '</tbody></table>'
    : '<p class="empty">No events at this input yet.</p>'
  $('journal').scrollTop = $('journal').scrollHeight
}
function download(data, name, type) {
  const url = URL.createObjectURL(new Blob([data], { type })),
    a = document.createElement('a')
  a.href = url
  a.download = name
  a.click()
  setTimeout(() => URL.revokeObjectURL(url), 2000)
}
function page(id) {
  buttons('#player button', 'tab', id)
  all('.page').forEach((el) => (el.hidden = el.id !== id))
}
function load(s, guide = false) {
  validate(s, types)
  const wasPlaying = playing
  const keep = locked
  // Check resources before interrupting the previous scene.
  configure(instantiate(module), s)
  batch = draftEngine = null
  slotMode = false
  panic(true, true)
  commit(s)
  if (!keep) panic(false)
  const i = s.scene
  sound([2, 3].includes(i) ? 2 : 0, [0, 15, 17, 31, 11, 5, 0][i])
  page(i === 2 ? 'kit' : i === 3 ? 'devices' : 'keys')
  if (i === 4) {
    $('trace').open = true
    $('filter').value = 11
    log = []
    trace()
  }
  if (guide)
    tell(
      [
        'Play C4. The recorder gets C, the synth gets a chord.',
        'Listen to USB 1 / 2 for the mic and echo.',
        'Play the pattern. Switch between Monitor and USB.',
        'Start audio. Low click on the left, high on the right.',
        'Open Signal log and send seven events.',
        'Detector returns to Synth 1 one tick later.',
        'Choose a MIDI pad, then connect a synth to an audio sink.',
      ][i],
    )
  if (wasPlaying && !locked) play()
}
function play() {
  playing = !playing
  command(1, +playing)
  status()
}
function init() {
  for (const id of ['save', 'open', 'undo', 'reset']) $(id).innerHTML = icon(id, 18)
  for (const id of ['midi', 'audio']) $(id).innerHTML = icon(id, 18) + $(id).textContent
  $('volumeIcon').innerHTML = icon('volume', 18)
  $('scene').innerHTML = names.map((v, i) => opt(i, v)).join('')
  $('scene').onchange = (e) => load(scene(+e.target.value), true)
  $('reset').onclick = () => load(scene(state.scene), true)
  $('undo').onclick = () => {
    if (undo.length) {
      commit(undo.pop(), false)
      refresh()
    }
  }
  $('save').onclick = () =>
    download(JSON.stringify(current(), null, 2), 'minimidi-patch.json', 'application/json')
  $('open').onclick = () => $('project').click()
  $('project').onchange = async (e) => {
    const file = e.target.files[0]
    e.target.value = ''
    if (!file) return
    try {
      if (file.size > 65536) throw Error('Patch too large')
      load(JSON.parse(await file.text()))
      tell('Patch loaded')
    } catch (e) {
      tell(e.message, true)
    }
  }
  $('panic').onclick = () => panic(!locked)
  $('enable').onclick = () => boot()
  $('volume').oninput = (e) => {
    $('vol').textContent = e.target.value + '%'
    send({ volume: e.target.value / 100 })
  }
  $('listen').onchange = (e) => send({ listen: +e.target.value })
  $('midi').onclick = () => sound(0)
  $('audio').onclick = () => sound(2)
  $('port').onchange = (e) => changePort(+e.target.value)
  $('batch').onclick = () => batchChange(false)
  $('apply').onclick = () => batchChange(true)
  all('#views button').forEach(
    (el) =>
      (el.onclick = () => {
        view = el.dataset.view
        board()
      }),
  )
  all('#player button').forEach((el) => (el.onclick = () => page(el.dataset.tab)))
  $('bpm').onchange = (e) =>
    mutate((s) => (s.bpm = Math.max(50, Math.min(195, Math.round(+e.target.value)))))
  $('play').onclick = play
  $('rec').onclick = () => {
    recording = !recording
    if (recording) {
      nTake = 0
      replaying = false
    }
    command(5, +recording)
    status()
  }
  $('replay').onclick = () => {
    replaying = !replaying
    recording = false
    command(6, +replaying)
    status()
  }
  $('knob').oninput = (e) => {
    $('colour').textContent = e.target.value
    command(4, 74, +e.target.value)
  }
  $('sustain').onclick = () => {
    pedal = !pedal
    $('sustain').setAttribute('aria-pressed', pedal)
    command(4, 64, pedal ? 127 : 0)
  }
  $('ext').onchange = (e) => {
    const v = +e.target.value
    mutate((s) => {
      s.absent = s.absent.filter((p) => p !== 12)
      if (v) s.absent.push(12)
      s.other = v === 2
    })
  }
  $('tdm').onchange = (e) => online(13, e.target.checked)
  $('stereo').onchange = (e) => mutate((s) => (s.stereo = !!+e.target.value))
  $('tick').onchange = (e) => mutate((s) => (s.tick = +e.target.value))
  $('remote').onclick = async () => {
    if (state.absent.includes(3)) return tell('TDM link disconnected')
    const id = epoch
    await command(12, 67, 112)
    setTimeout(() => {
      if (epoch === id) command(12, 67, 0)
    }, 280)
  }
  $('loadclip').onclick = () => $('file').click()
  $('file').onchange = async (e) => {
    const file = e.target.files[0]
    e.target.value = ''
    if (!file) return
    try {
      if (file.size > 32000000) throw Error('Select an audio file below 32 MB')
      await boot()
      const buf = await audio.decodeAudioData(await file.arrayBuffer())
      clip = buf.getChannelData(0).slice(0, 48000 * 8)
      send({ clip })
      tell('Mic loops ' + Math.min(8, buf.duration).toFixed(2) + ' seconds of ' + file.name)
    } catch (e) {
      tell('Cannot load audio. ' + e.message, true)
    }
  }
  $('unload').onclick = () => {
    clip = null
    send({ cmd: [11, 0] })
    tell('Mic test pulses restored')
  }
  $('bounce').onclick = bounce
  $('pattern').innerHTML = Array.from(
    { length: 16 },
    (_, i) =>
      `<label>${i + 1}<select aria-label="Step ${i + 1}">${Array.from({ length: 129 }, (_, n) => opt(n - 1, midiNote(n - 1))).join('')}</select></label>`,
  ).join('')
  all('#pattern select').forEach(
    (el, i) => (el.onchange = () => mutate((s) => (s.steps[i] = +el.value))),
  )
  for (let i = 0; i < 2; i++) {
    const el = $('slot' + (i + 1))
    el.innerHTML = portOptions(ports(2))
    el.onchange = () => mutate((s) => (s.slots[i] = +el.value))
  }
  $('slots').onclick = () => {
    slotMode = !slotMode
    view = 'pads'
    sound(2, state.slots[0])
  }
  slide($('snare'), (s, v) => {
    s.snare = v
    $('snareAmt').textContent = v + '%'
  })
  $('filter').innerHTML = opt(-1, 'All MIDI') + portOptions([...ports(1), ...ports(0)], 11)
  $('filter').onchange = trace
  $('trace').ontoggle = trace
  $('probe').onclick = () => command(7)
  $('clear').onclick = () => {
    log = []
    trace()
  }
  $('csv').onclick = () =>
    download(
      'frame,port,status,a,b,cable,origin\n' +
        log.map((r) => [...r.slice(0, 5), r[5] >> 8, r[5] & 255].join(',')).join('\n'),
      'events.csv',
      'text/csv',
    )
  piano()
  let stored
  try {
    stored = localStorage.getItem('mini-patch-1')
    if (stored) commit(validate(JSON.parse(stored), types), false)
  } catch (e) {
    tell('Previous patch could not be restored', true)
    stored = null
  }
  if (!stored) commit(state, false)
  refresh()
  draw()
  status()
}
init()

// An isolated render never rewinds the player, empties the take or changes the live rig.
async function bounce() {
  if (locked) return tell('Resume before exporting')
  if (batch) return tell('Apply or cancel the draft first')
  $('bounce').disabled = true
  const renderEpoch = epoch
  try {
    const rig = new Renderer(module, () => {})
    const pair = +$('listen').value
    rig.receive({ config: state, clip, listen: pair, volume: 1 })
    const stop = 32 * Math.floor((48000 * 15) / state.bpm)
    const frames = stop + 48000,
      buffer = new ArrayBuffer(44 + frames * 4)
    const v = new DataView(buffer)
    const str = (i, s) => [...s].forEach((c, j) => v.setUint8(i + j, c.charCodeAt(0)))
    str(0, 'RIFF')
    str(8, 'WAVEfmt ')
    str(36, 'data')
    for (const [at, n] of [
      [4, buffer.byteLength - 8],
      [16, 16],
      [24, 48000],
      [28, 192000],
      [40, frames * 4],
    ])
      v.setUint32(at, n, true)
    for (const [at, n] of [
      [20, 1],
      [22, 2],
      [32, 4],
      [34, 16],
    ])
      v.setUint16(at, n, true)
    // Stop before the 33rd attack, even when it falls inside a render block.
    rig.receive({ cmd: [17, 32] })
    const left = new Float32Array(128),
      right = new Float32Array(128)
    let peak = 0
    for (let base = 0; base < frames; base += 128) {
      if (base % 16384 === 0) {
        await new Promise((resolve) => setTimeout(resolve, 0))
        if (renderEpoch !== epoch) return
      }
      rig.process(left, right)
      for (let i = 0; i < Math.min(128, frames - base); i++) {
        peak = Math.max(peak, Math.abs(left[i]), Math.abs(right[i]))
        v.setInt16(44 + 4 * (base + i), left[i] * 32767, true)
        v.setInt16(46 + 4 * (base + i), right[i] * 32767, true)
      }
    }
    if (peak === 0) return tell('Silent pair. Check Sequence and the selected audio outputs.')
    download(buffer, 'minimidi-pattern.wav', 'audio/wav')
    tell('Saved two passes and one second of spill')
  } finally {
    $('bounce').disabled = false
  }
}
