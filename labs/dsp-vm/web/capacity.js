import init from './r70.js'

const el = id => document.getElementById(id)
const main = document.querySelector('main')
const score = JSON.parse(el('score').textContent)
const label = id => String(id).padStart(2, '0')
const audio = id => 'A' + label(id)
const pair = v => v.join('–')
let engine, state, workers, codecs, guard, mode, pending, version = 0

function call(fn, ...args) {
  state = JSON.parse(engine.UTF8ToString(fn(...args)))
  return state.result
}
function message(text, warn = false) {
  el('feedback').textContent = text
  el('feedback').classList.toggle('warn', warn)
}
function inventory() {
  const tiles = el('matrix')
  const focus = document.activeElement?.dataset.codec
  tiles.replaceChildren()
  el('found').textContent = workers + codecs + (codecs || workers === 16 ? ' discovered' : ' simulated')
  const used = state.owners.filter(Boolean).length
  const p = workers === 16 || codecs ? 'P' : 'Z'
  el('active').textContent = codecs ? used + ' / ' + state.pairs + (state.phase === 3 ? ' reserved' : ' duplex')
    : state.returns + ' / ' + workers + ' returns'
  for (let id = 1; id <= codecs + workers; ++id) {
    const isCodec = id <= codecs
    const tile = document.createElement(isCodec ? 'button' : 'div')
    const pos = id - codecs
    const slot = state.owners.indexOf(id)
    const lane = mode >= 3 ? (pos - 1) % 3 + 1 : (pos - 1) % 4
    let css, text
    if (isCodec) {
      tile.dataset.codec = id
      css = slot >= 0 ? 'live' : 'idle'
      text = slot >= 0 ? 'Pair ' + (slot + 1) : 'Idle'
      if (slot === state.slot && state.phase === 3) { css = 'hold'; text = 'Held' }
      if (id === pending) { css = 'pick'; text = 'Next' }
      tile.disabled = state.phase !== 0
    } else {
      css = pos <= state.returns ? 'worker' : 'park'
      text = pos <= state.returns ? 'D' + lane : 'Idle'
    }
    const name = isCodec ? audio(id) : p + label(pos)
    tile.className = 'tile ' + css
    tile.title = name + ' · ' + (workers + codecs === 16 ?
      'bay ' + ((id - 1) % 4 + 1) + ', height 0x' + [70,71,73,77][Math.floor((id-1)/4)] : 'worker ' + pos)
    tile.innerHTML = name + '<em>' + text + '</em>'
    tiles.append(tile)
    if (tile.dataset.codec && tile.dataset.codec === focus) tile.focus({preventScroll:true})
  }
}

function wires() {
  const lines = el('lines')
  lines.replaceChildren()
  function wire(label, description) {
    const row = document.createElement('div')
    row.className = 'wire'
    row.textContent = label
    row.title = description
    const bar = document.createElement('div')
    bar.className = 'bits'
    row.append(bar)
    lines.append(row)
    return (kind, bits, name = '') => {
      if (!bits) return
      const part = document.createElement('span')
      part.className = kind
      part.style.width = bits * 100 / 256 + '%'
      part.title = (name || kind) + ' · ' + bits + ' bits'
      part.textContent = name
      bar.append(part)
    }
  }
  for (const tx of [true,false]) {
    const add = wire(tx ? 'TX' : 'RX',tx ? 'CODEC_TX · ADC returns' : 'CODEC_RX · Base playback')
    for (let i=0; i<state.pairs; ++i) {
      const id = state.owners[i]
      const held = state.phase === 3 && i === state.slot
      add(held ? 'unknown' : id ? 'codec' : '',32,held ? '?' : id ? audio(id) : '')
      add(tx && id ? 'guard' : '',guard)
    }
  }
  for (let i=0;i<4;i++) {
    const add = wire('D' + i,'MCU_D' + i)
    const numbered = mode >= 3
    if (numbered && !i) {
      if (workers) add('base',256,'Base · frame + controls + audio')
      continue
    }
    let id = i + !numbered
    if (id > state.returns) continue
    if (numbered) add('guard',64,'')
    else { add('base',state.baseBits,'Base'); add('guard',guard) }
    for (;id<=state.returns;id+=numbered ? 3 : 4) {
      add('worker',state.workerBits,(workers < 8 ? 'Z' : 'P') + label(id))
      if (mode !== 4) add('guard',guard)
    }
  }
  const route = workers ? state.inputs + ' stereo feeds from Base · ' + state.returns +
    ' stereo returns on four lines. Three lines would carry ' + state.returns3 + '.' :
    'TX carries the active ADC returns. RX sends playback at the same offsets. The four MCU lines are free.'
  el('route').textContent = route
}

function numbers() {
  const m = state
  const metrics = el('metrics')
  metrics.replaceChildren()
  function show(title,value,note) {
    const box = document.createElement('div')
    box.className = 'metric'
    box.innerHTML = '<span>' + title + '</span><strong>' + value + '</strong><p>' + note + '</p>'
    metrics.append(box)
  }
  show('Codec pairs',m.pairs + ' duplex',m.feeds + ' independent playback-only feeds. One feed can have many listeners.')
  show('Guard per handoff', (guard / 12.288).toFixed(3) + ' µs',
    'Allow for wrap too. A nominal gap alone cannot prove electrical release.')
  show('Base DMA buffers', (m.bytes/1024) + ' KiB', 'Double-buffered 32-frame blocks at planned capacity. Control queues cost extra.')
  show('5 V startup',pair(m.start) + ' mA', 'All fitted boards count, including idle ones. No allowance for attached USB loads.')
  show('5 V running',pair(m.run) + ' mA','Current grants only. Both power ranges are estimates.')
  show('BCLK load',pair(m.clock) + ' pF','FS ' + pair(m.fs) + ' pF. Shared 12.288 MHz clock with 40.69 ns per ideal half-cycle.')
  if (workers) {
    show('Control budget',m.grants + ' packets', 'Per Base lane per 32 frames after one service record. Allow eight 16-bit words per packet.')
    show('Votes',m.acks ? m.acks + ' packets' : (m.setupUs/1000).toFixed(2) + ' ms',
      m.acks ? 'Per worker per block before other uplink traffic.' : 'At least one I²C readback transaction per worker, serialized for the group.')
    show('Full FM gate maps',m.gates + ' workers','Keep the inputs, or spend those bits on gates for up to ' + m.gatesNoAudio + ' workers. Excludes new grants.')
  }
  const take = score[(m.returns || 5)-1]
  el('headroom').dataset.parts = take.workers
  const trim = Math.max(0,20*Math.log10(take.peakBeforeClamp / 32767))
  el('headroom').textContent = take.workers + ' parts · ' + take.clippedFrames + ' clipped frames out of 105,600. ' +
    (trim ? 'Reduce the sum by at least ' + (Math.ceil(trim*10)/10).toFixed(1) + ' dB for this score.' : 'This take fits at unity gain.')
}
function paint() {
  main.dataset.phase = ['ready','waiting','quiet','held'][state.phase]
  inventory()
  wires()
  numbers()
}
function reset() {
  ++version
  pending = 0
  workers = +el('population').value
  codecs = [0,8].includes(workers) ? 16-workers : 0
  guard = +el('guard').value
  mode = +el('layout').value
  el('options').hidden = !codecs
  el('layout').disabled = !workers
  el('fail').checked = false
  call(engine._configure,workers,codecs,guard,mode)
  for (let n=1;n<=state.pairs;n++) call(engine._choose,n,0)
  paint()
  if (codecs) message(state.pairs === codecs ? 'All codecs fit. Tap a green tile to release it.' :
      'Try ' + audio(codecs) + ', then A01. Swap the pair without moving another route.')
  else message(['Packed stereo leaves votes to I²C. No full frame number fits alongside the stereo input.',
    'Each return adds a 16-bit status word. The Base still has only 16 control bits per frame.',
    'Each sample carries a 16-bit message. Using both Base message words for frame identity would consume all control space.',
    'D0 carries the frame number. Other lines share writers. This still needs a physical release test.',
    'One writer per line. D0 belongs to Base, leaving three return lines.'][mode])
}
async function choose(id) {
  if (state.phase) return
  const slot = state.owners.indexOf(id)
  if (slot < 0) {
    if (id === pending) { pending = 0; paint(); message('Selection cancelled. All routes unchanged.'); return }
    const code = call(engine._choose,id,0)
    pending = code === 1 ? id : 0
    paint()
    message(pending ? 'Full · ' + state.pairs + ' pairs. Choose a green tile to replace with ' + audio(id) + '. All routes still playing.' :
      audio(id) + ' active on pair ' + (state.owners.indexOf(id)+1) + '.', !!pending)
    return
  }
  const token = version
  const success = !el('fail').checked
  const tx = +el('setup').value
  const gap = state.gap[tx === 1 ? 0 : 1]
  const other = state.owners.filter(Boolean).length - 1
  const wait = () => new Promise(resolve=>setTimeout(resolve,370))
  if (call(engine._choose,pending,id)) return
  const ticket = state.ticket
  paint()
  message('Waiting for ' + audio(id) + ' to release pair ' + (slot+1) + '…')
  await wait()
  if (version !== token) return
  if (call(engine._release,ticket,+success)) {
    pending = 0
    paint()
    message('Release unconfirmed. Pair ' + (slot+1) + ' held. No new writer. Reset to start a fresh model.',true)
    return
  }
  paint()
  message('Pair ' + (slot+1) + ' quiet · ' + gap + ' frames. Other routes continue. Shown in slow motion.')
  await wait()
  if (version !== token) return
  if (call(engine._enable,ticket,1,gap,tx)) throw Error('Model rejected the planned transition')
  const event = pending ? audio(id) + ' → ' + audio(pending) + ' · ' + gap + ' frames quiet (' + gap/48 + ' ms)' : audio(id) + ' released'
  pending = 0
  paint()
  message(event + ' · ' + other + ' other pairs unchanged.')
}

try {
  engine = await init()
  for (const id of ['population','guard','layout']) el(id).addEventListener('change',reset)
  el('reset').addEventListener('click',reset)
  el('matrix').addEventListener('click',e=>{
    const target = e.target.closest('[data-codec]')
    if (target) choose(+target.dataset.codec)
  })
  for (const item of score.slice(0,5)) {
    const bar = document.createElement('div')
    const hot = +item.clippedFrames > 0
    bar.className = 'scale' + (hot ? ' hot' : '')
    const ratio = item.peakBeforeClamp/32767
    bar.innerHTML = '<span>' + item.workers + ' × 12</span><i><b style="width:' + ratio*100/1.5 +
      '%;--limit:' + 100/ratio + '%"></b></i><span>' + item.clippedFrames + ' clipped</span>'
    el('meter').append(bar)
  }
  reset()
  main.inert = false
} catch (error) {
  message('Planner failed to load. ' + error.message,true)
  throw error
}
