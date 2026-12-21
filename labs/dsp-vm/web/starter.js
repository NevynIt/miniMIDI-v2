import init from './r64.js'
import { wav } from './audio.js'

const el = id => document.getElementById(id)
const data = JSON.parse(el('results').textContent)
const label = ['D4 · F4 · A4 · C5. Each strike is stronger than the last.',
  'Two players strike D4. Only the first holds the pedal while the second moves to A4.',
  'Eight notes land together. The original Duo can keep just the last two.',
  'Eight identical attacks. Switch to Duo ×8 at original gain to see the mix clip.',
  'Play a ninth note, lift the old key, then borrow a release tail for a high F.',
  'Lift A4 after 233 frames. The release starts partway up the attack.']
const names = ['C4','C♯4','D4','D♯4','E4','F4','F♯4','G4','G♯4','A4','A♯4','B4','C5']
const letters = 'AWSEDFTGYHUJK'
const buttons = [...el('scores').children]
const number = n => Number(n).toLocaleString('en-US')
const canvas = el('wave')
let module, samples, scene = 0, note = 69, gate, url, player, raf

function graph() {
  if (!samples) return
  const w = canvas.width = Math.round(canvas.clientWidth * devicePixelRatio)
  const h = canvas.height = Math.round(canvas.clientHeight * devicePixelRatio)
  const ctx = canvas.getContext('2d')
  const cut = Math.floor(w * gate / samples.length)
  ctx.fillStyle = '#211f31'
  ctx.fillRect(cut,0,w-cut,h)
  ctx.fillStyle = '#869daf30'
  for (let x = 1; x < 8; x++) ctx.fillRect(w*x/8,0,1,h)
  for (let y = 1; y < 4; y++) ctx.fillRect(0,h*y/4,w,1)
  const fit = el('zoom').getAttribute('aria-pressed') === 'true'
  const gain = fit ? Math.max(1,Math.min(64,Math.floor(26300 / module._statAt(3)))) : 1
  el('zoom').textContent = fit ? 'Fit ×'+gain : 'Full scale'
  const scale = h * 0.47 * gain / 32768
  for (let x = 0; x < w; x++) {
    const start = Math.floor(x*samples.length/w)
    const end = Math.floor((x+1)*samples.length/w)
    let low = samples[start], high = low
    for (let j = start+1; j < end; j++) {
      low = Math.min(low,samples[j])
      high = Math.max(high,samples[j])
    }
    ctx.fillStyle = high === 32767 || low === -32768 ? '#ffb369' : x < cut ? '#8de8c6' : '#c3afff'
    ctx.fillRect(x,h/2-high*scale,1,1+(high-low)*scale)
  }
  ctx.fillStyle = '#c3afffa0'
  ctx.fillRect(cut,0,devicePixelRatio,h)
}
function stop() {
  cancelAnimationFrame(raf)
  player?.pause()
  player = null
  el('cursor').hidden = true
  el('play').textContent = '▶ Listen'
  for (const key of el('keyboard').children) key.classList.remove('live')
}
async function listen() {
  if (player) return stop()
  const audio = labSound.media(new Audio(url))
  player = audio
  audio.volume = 0.18
  el('play').textContent = '■ Stop'
  audio.onended = () => { if (player === audio) stop() }
  try {
    await audio.play()
    if (player !== audio) return
    const cursor = el('cursor')
    cursor.hidden = false
    const tick = () => {
      cursor.style.left = (100 * audio.currentTime * 48000 / samples.length) + '%'
      raf = requestAnimationFrame(tick)
    }
    tick()
  } catch {
    if (player === audio) {
      stop()
      el('status').textContent = 'Playback unavailable. Download the WAV to keep this take.'
    }
  }
}
function draw() {
  stop()
  el('status').textContent = ''
  const velocity = +el('velocity').value
  const path = +el('instrument').value
  const ptr = module._render(path,scene,velocity,note)
  if (!ptr) throw Error('Could not render the selected score')
  const stat = module._statAt
  samples = module.HEAP16.slice(ptr/2,ptr/2+stat(0))
  gate = stat(5)
  if (url) URL.revokeObjectURL(url)
  url = URL.createObjectURL(wav([samples],48000,true))
  const hash = (stat(1)>>>0).toString(16).padStart(8,'0')
  el('save').href = url
  el('save').download = 'SoftKeys-'+hash+'.wav'
  el('digest').textContent = number(samples.length)+' frames · PCM hash '+hash
  el('duration').textContent = (samples.length/48000).toFixed(2)+' s'
  el('release').textContent = 'Last release '+(gate/48).toFixed(1)+' ms'
  el('vel').textContent = velocity
  el('voices').textContent = stat(2)+(stat(2)===1?' voice':' voices')
  el('peak').textContent = (stat(3)?(20*Math.log10(stat(3)/32768)).toFixed(1):'−∞')+' dBFS'
  el('clips').textContent = number(stat(4))+' clipped'
  el('clips').classList.toggle('hot',!!stat(4))
  el('story').textContent = scene===6 ? names[note-60]+' · held for 300 ms, then released.' : label[scene]
  buttons.forEach(b => b.setAttribute('aria-pressed',+b.value===scene))
  graph()
  return hash
}
// R82 publishes board cycles. The browser only replays the matching R64 score.
function boardTrials() {
  const paths = ['duo','next2','compact2','shared2','raw8','quiet8','next','compact','shared']
  const scores = ['touch','pedal','chord','unison','steal','short','note']
  const names = ['Soft Keys','Compact','Native · Duo sine','Duo VM']
  const widths = [...el('widths').children]
  const us = cycles => number(+(cycles/125).toFixed(2))+' µs'
  let width = 32
  function choose(row) {
    scene = scores.indexOf(row.scene)
    note = 69
    el('instrument').value = paths.indexOf(row.path)
    el('velocity').value = 127
    if (draw() !== row.hash) el('status').textContent = 'This render differs from the board’s PCM checksum.'
    el('play').focus({preventScroll:true})
    document.querySelector('.deck').scrollIntoView({block:'center'})
  }
  function compare() {
    widths.forEach(b => b.setAttribute('aria-pressed',+b.value===width))
    const budget = width * 125000 / 48
    const phrase = el('phraseYD').value
    const eight = +el('gainYD').value === 8
    const ids = eight ? [8,7,6,5] : [3,2,1,0]
    const results = data.yd.filter(r=>r.width===width)
    const rows = ids.map(i=>results.find(r=>r.path===paths[i] && r.scene===phrase))
    el('budget').textContent = us(budget)+' per block'
    el('metersYD').replaceChildren(...rows.map((r,i)=>{
      const b = document.createElement('button')
      b.dataset.path = r.path
      b.classList.toggle('late',!!r.misses)
      b.style.setProperty('--cost',Math.min(100,100*r.worst/budget)+'%')
      b.innerHTML = '<strong>'+names[i]+'</strong><span class="meter"></span>'+
        '<b>'+us(r.worst)+'</b><span>'+number(r.misses)+' / '+number(r.blocks)+' late</span>'
      b.onclick = () => choose(r)
      return b
    }))
    const vm = rows[3]
    el('memoryYD').textContent = 'Soft Keys used '+number(268+32*Number(el('gainYD').value))+
      ' bytes of state and no heap. Duo used '+number(vm.live)+' heap bytes, peaking at '+
      number(vm.loadPeak)+' while loading. Stack high water for this phrase was '+
      number(rows[0].stackRender)+' bytes for Soft Keys and '+number(vm.stackRender)+' for Duo, including the test harness.'
    const edges = ['shared16','compact16'].map((path,i)=>{
      const trials = results.filter(r=>r.path===path)
      const firstLate = trials.find(r=>r.misses)
      const last = trials.find(r=>r.notes===firstLate.notes-1)
      const grid = document.createElement('div')
      grid.innerHTML = '<strong>'+names[i]+' · '+last.notes+' on time</strong>'+
        trials.map(r=>'<span class="'+(r.misses?'late':'')+'" title="'+us(r.worst)+' · '+
          number(r.misses)+' late">'+r.notes+'</span>').join('')
      return {grid,last}
    })
    el('pressureYD').replaceChildren(...edges.map(e=>e.grid))
    const limit = edges[0].last
    const single = results.find(r=>r.path==='vm16' && r.notes===1)
    el('edgeYD').textContent = 'At '+limit.notes+' attacks Soft Keys had just '+us(budget-limit.worst)+
      ' to spare. We’d start with eight and leave room for the rest of the firmware. Even one note in this Duo VM patch took '+us(single.worst)+' at its peak.'
  }
  for (const b of widths) b.onclick = () => { width = +b.value; compare() }
  el('phraseYD').onchange = el('gainYD').onchange = compare
  compare()
}
function costs() {
  const rows = data.arm.filter(d=>d.board===el('board').value)
  const names = ['Studio alone','Duo','Native · Duo sine','Compact','Soft Keys']
  const cell = (v,delta) => '<td>'+number(v)+(delta?' <span>+'+number(delta)+'</span>':'')+'</td>'
  el('sizes').innerHTML = rows.map((r,i) =>
    '<tr class="'+(i===4?'best':'')+'"><td>'+names[i]+'</td>'+
    cell(r.flash,+r.deltaFlash)+cell(r.staticSRAM,+r.deltaSRAM)+
    '<td>'+['—','1,680','32','32','32'][i]+'</td></tr>').join('')
  el('saving').textContent = 'Borrowing the FM table saves '+(rows[3].flash-rows[4].flash)+
    ' bytes of flash and '+(rows[3].staticSRAM-rows[4].staticSRAM)+' bytes of SRAM over Compact.'
  const time = p => (+data.host[p]/1000).toFixed(2)+' µs'
  el('time').textContent = 'On the desktop, the eight-note chord took '+time('shared')+
    ' per 32 frames with Soft Keys and '+time('quiet8')+' with Duo ×8 at gentle gain. Medians include mixing. Both Pico builds were linked offline.'
}
function playKey(i) {
  scene = 6
  note = 60+i
  draw()
  el('keyboard').children[i].classList.add('live')
  listen()
}
async function setup() {
  module = await init()
  let white = 0
  names.forEach((name,i) => {
    const button = document.createElement('button')
    button.setAttribute('aria-label','Play '+name)
    if (name.includes('♯')) {
      button.className = 'black'
      button.style.left = (white*12.5)+'%'
      button.textContent = letters[i]
    } else {
      white++
      button.innerHTML = '<span>'+name+'</span>'+letters[i]
    }
    button.onclick = () => playKey(i)
    el('keyboard').append(button)
  })
  document.addEventListener('keydown',e => {
    if (e.altKey || e.ctrlKey || e.metaKey || e.repeat || e.target.matches('select,input')) return
    const i = letters.indexOf(e.key.toUpperCase())
    if (i>=0 && e.key.length===1) playKey(i)
  })
  for (const b of buttons) b.onclick = () => { scene = +b.value; draw() }
  el('zoom').onclick = () => {
    el('zoom').setAttribute('aria-pressed',el('zoom').getAttribute('aria-pressed') !== 'true')
    graph()
  }
  el('instrument').onchange = e => { draw(); e.target.blur() }
  el('velocity').oninput = draw
  el('velocity').onpointerup = e => e.target.blur()
  el('play').onclick = listen
  el('board').onchange = costs
  window.addEventListener('resize',graph)
  window.addEventListener('pagehide',stop)
  draw()
  costs()
  boardTrials()
  el('lab').inert = false
  if (location.hash === '#yd') el('yd').scrollIntoView()
}
setup().catch(e=>{ el('status').textContent='The instruments could not load. '+e.message })
