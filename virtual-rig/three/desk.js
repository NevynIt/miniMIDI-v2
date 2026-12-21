import { connect } from './client.js'
import { appendTrace, compatible, devices, inputs, outputs, ports } from './ports.js'
import { controller } from './controller.js'
import { sequencer } from './sequencer.js'
import { synth } from './synth.js'

const $ = selector => document.querySelector(selector)
const role = document.body.dataset.role
const icons = {
  controller: '<rect x="2" y="4" width="20" height="16" rx="3"/><path d="M7 4v9m5-9v9m5-9v9"/>',
  sequencer: '<path d="M2 7h6m4 0h9M4 12h11m3 0h4M2 17h3m4 0h9"/>',
  synth: '<path d="M1 12h3l3-9 5 18 4-14 3 10 2-5h2"/>',
  arrow: '<path d="M6 18 18 6M7 6h11v11"/>',
  download: '<path d="M12 3v12m-5-5 5 5 5-5M4 16v4h16v-4"/>',
}
function icon(name) {
  return '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' + icons[name] + '</svg>'
}

const tabs = new Map()
for (const [id, device] of Object.entries(devices)) {
  const tab = document.createElement('a')
  tab.className = id
  tab.innerHTML = icon(id) + '<strong>' + device.name + '</strong><small></small>'
  if (id === role) tab.setAttribute('aria-current', 'page')
  else {
    tab.href = device.page
    tab.target = '_blank'
    tab.rel = 'noopener'
    tab.insertAdjacentHTML('beforeend', icon('arrow'))
  }
  $('nav').append(tab)
  tabs.set(id, tab)
}

$('main').insertAdjacentHTML('beforeend', `
  <div class="panels">
    <section class="matrix">
      <div class="bar"><h2>MIDI cables</h2><span id="routes"></span></div>
      <table aria-label="Toggle a cable from an output row to an input column">
        <thead><tr><th>Out ↓<br>In →</th></tr></thead>
        <tbody></tbody>
      </table>
      <p class="hint">Select a jack to patch or cut. Pending cables wait for both tabs.</p>
    </section>
    <section class="trace">
      <div class="bar">
        <h2>MIDI trace</h2>
        <button id="save" title="Save the last 512 entries as JSON">${icon('download')} JSON</button>
      </div>
      <div class="log-head"><span>Event</span><span>Route</span><span>Bytes</span><span>Late · ms</span></div>
      <div id="rows" tabindex="0" aria-label="Latest MIDI traffic, newest first"></div>
      <p class="hint" id="timing"></p>
    </section>
  </div>
`)

function heading(id) {
  const { role, name } = ports[id]
  return '<th class="' + role + '"><small>' + devices[role].name + '</small>' + name + '</th>'
}
for (const input of inputs) $('.matrix thead tr').insertAdjacentHTML('beforeend', heading(input))
const switches = []
for (const from of outputs) {
  const row = $('.matrix tbody').insertRow()
  row.innerHTML = heading(from)
  for (const to of inputs) {
    const cell = row.insertCell()
    if (!compatible(from, to)) {
      cell.textContent = '—'
      continue
    }
    const button = document.createElement('button')
    button.id = from + '-' + to
    button.className = ports[from].role
    button.title = ports[from].name + ' → ' + ports[to].name +
      (from === 'play' && to === 'capture' ? ' · repeating 125 ms return' : '')
    button.onclick = () => client.patch(from, to, button.getAttribute('aria-pressed') !== 'true')
    cell.append(button)
    switches.push({ button, from, to })
  }
}

function patchView(online, cables) {
  let active = 0
  for (const { button, from, to } of switches) {
    const enabled = cables.includes(from + '>' + to)
    const both = online[ports[from].role] && online[ports[to].role]
    const label = !enabled ? 'Off' : both ? 'Active' : 'Pending'
    if (enabled && both) active++
    button.disabled = !online[role]
    button.dataset.state = label
    button.textContent = label
    button.setAttribute('aria-pressed', enabled)
    button.setAttribute('aria-label', button.title + ' · ' + label)
  }
  $('#routes').textContent = active + ' active · ' + (cables.length - active) + ' pending'
}

let entries = []
let queued = false
function drawTrace() {
  queued = false
  if (document.hidden) return
  const rows = $('#rows')
  const fragment = document.createDocumentFragment()
  for (const e of entries.slice(-64).reverse()) {
    const row = document.createElement('div')
    const event = e.seq ? '#' + e.seq : e.gen ? 'tab ' + e.gen : 'rig'
    const route = e.from ? ports[e.from].name + (e.to ? ' → ' + ports[e.to].name : '') :
      devices[e.role]?.name ?? 'Rig'
    const hex = e.bytes?.map(b => b.toString(16).padStart(2, '0')).join(' ').toUpperCase()
    const received = e.kind === 'received'
    const cells = [event, route, hex ?? '·', received ? (e.received - e.due).toFixed(2) : e.kind]
    for (const text of cells) {
      const span = document.createElement('span')
      span.textContent = text
      row.append(span)
    }
    row.className = received ? ports[e.from].role : 'info'
    row.title = new Date(e.time).toISOString() + ' · ' + e.kind + (received ? (e.hidden ? ' in background' : ' in foreground') : '')
    fragment.append(row)
  }
  rows.replaceChildren(fragment)
  const arrivals = entries.filter(e => e.kind === 'received')
  const late = arrivals.map(e => e.received - e.due).sort((a, b) => a - b)
  $('#timing').textContent = late.length ?
    late.length + ' received · ' + arrivals.filter(e => e.hidden).length + ' hidden · p95 ' +
      late[Math.ceil(0.95 * late.length) - 1].toFixed(2) + ' ms late' :
    'Timing starts when a destination receives MIDI.'
}

function addTrace(e) {
  appendTrace(entries, e)
  if (!queued && !document.hidden) {
    queued = true
    // Let the through note and light return arrive before rebuilding the table.
    setTimeout(drawTrace, 30)
  }
}
document.addEventListener('visibilitychange', drawTrace)
$('#save').onclick = () => {
  const a = document.createElement('a')
  a.href = URL.createObjectURL(new Blob([JSON.stringify(entries, null, 2)], { type: 'application/json' }))
  a.download = 'virtual-rig.json'
  a.click()
  setTimeout(() => URL.revokeObjectURL(a.href), 1000)
}

function message(text, warning = false) {
  $('#notice span').textContent = text
  $('#notice').classList.toggle('warning', warning)
}
function error(reason) { message(reason, true) }

const monitor = synth(error)
const instrument = role === 'synth' ? monitor : { controller, sequencer }[role](events => {
  monitor.preview(events)
  client.send(events)
}, error)
function state({ online, cables, paused }) {
  const here = online[role]
  for (const [id, tab] of tabs) {
    const peer = online[id]
    // A second navigation into a live tab would discard its current take.
    if (peer) tab.removeAttribute('href')
    else if (id !== role) tab.href = devices[id].page
    tab.classList.toggle('connected', !!peer)
    tab.querySelector('small').textContent = !peer ? (id === role ? 'Offline' : 'Open tab') :
      (id === role ? 'This tab' : peer.hidden ? 'Background' : 'Online')
  }
  $('#retry').hidden = !!here
  $('#status').textContent = Object.keys(online).length + ' / 3 online'
  $('#panic').disabled = !here
  $('#panic').textContent = paused ? 'Resume' : 'Panic'
  $('#panic').classList.toggle('held', paused)
  patchView(online, cables)
  const live = new Set(Object.values(online).map(peer => peer.gen))
  instrument.update(live, !!here && !paused)
  if (instrument !== monitor) monitor.update(live, !!here && !paused)
  if (paused) return error('Panic is holding all notes silent. Edit cables or choose Resume.')
  if (cables.includes('play>capture')) return error('Play loops back to Capture every 125 ms. Cut the cable to stop repeats.')
  const missing = Object.keys(devices).filter(id => !online[id]).map(id => devices[id].name)
  if (missing.length) message('Open ' + missing.join(' and ') + ' above to patch the tabs together. You can also play a local preview here.')
  else message({
    controller: 'Play a phrase or hold a chord. Green lights show feedback from Synth.',
    sequencer: 'Keys pass through to Play. Record a new take from the controller, then replay it.',
    synth: 'Sound stays in this tab. The Lights output sends pad feedback even when muted.',
  }[role])
}

const client = connect(role, {
  state, error,
  midi(event) {
    const reply = instrument.midi(event)
    if (role === 'sequencer' && reply) monitor.preview([reply], event.via)
    return reply
  },
  history(trace) { entries = trace; drawTrace() },
  trace: addTrace,
  offline(reason) {
    state({ online: {}, cables: [], paused: false })
    $('#status').textContent = 'Offline'
    error(reason)
  },
})
$('#panic').onclick = () => client.panic(!$('#panic').classList.contains('held'))
$('#retry').onclick = () => client.join()
instrument.update(new Set(), false)
client.join()
