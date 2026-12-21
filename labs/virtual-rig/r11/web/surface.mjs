import {appendTrace,clock,ports} from './ports.js'
import {note,phrase,scheduled} from './phrase.js'
import {cables,steps,levelWrite} from './protocol.mjs'
import {bindWebMIDI,virtualAPC} from './midi.mjs'
import {connect,hosted,fragment} from './client.mjs'
import {listenControl} from './listen.mjs'
import {workstation} from './session.mjs'
import {studio} from './studio.mjs'

const $=id=>document.getElementById(id)
const text=(id,value)=>{ $(id).textContent=value }
let secondary=new URL(location.href).searchParams.has('surface')
const apc=$('apc')
let online, gen, shownVersion=-1, latched=false, connected=true, plugged=true
let trace=[], dirty=false, blocked=0
const lamps=new Map(), rendered=new Set()

function warn(msg) {
  text('notice',msg)
  $('notice').hidden=!msg
}

const audio=listenControl($('listen'),warn)
function sendNotes(events) {
  audio.preview(events,gen)
  link.send(events)
}
const serverRTT=document.querySelector('.safe')
const surfaceURL='?surface'+fragment
if (hosted) {
  $('invite').hidden=false
  serverRTT.textContent='Connecting…'
  serverRTT.title='Round trip to the room server. Musical events can take several trips.'
  const rig=document.createElement('a')
  rig.className='division'
  rig.href='../'
  rig.textContent='Virtual Rig'
  document.querySelector('.division').replaceWith(rig)
}
const cableButtons=new Map()
for (const cable of cables) {
  const [from,to]=cable.split('>')
  const button=document.createElement('button')
  button.dataset.cable=cable
  button.append(ports[from].name+' → '+ports[to].name,document.createElement('b'))
  button.onclick=()=>link.patch(cable,!online.cables.includes(cable))
  $('cables').append(button)
  cableButtons.set(cable,button)
}
for (const value of steps) {
  const button=document.createElement('button')
  button.setAttribute('aria-label','Set master to '+value)
  button.onclick=()=>controller.input(true,[176,7,value])
  button.title=String(value)
  $('meter').append(button)
}

function drawTrace() {
  dirty=false
  const receipts=trace.filter(m=>m.kind==='received')
  const times=receipts.map(m=>m.received-m.due).sort((a,b)=>a-b)
  const p95=times.length ? times[Math.ceil(.95*times.length)-1].toFixed(1) : '—'
  text('summary',times.length+' received · p95 '+p95+' ms')
  text('loops',trace.filter(m=>m.kind==='loop blocked').length+' blocked')
  const fragment=document.createDocumentFragment()
  for (const row of trace.slice(-60).reverse()) {
    const div=document.createElement('div')
    const hex=row.bytes?.map(n=>n.toString(16).padStart(2,'0')).join(' ').toUpperCase()
    const info=row.kind==='received' ? (row.received-row.due).toFixed(2) : row.kind
    const name=key=>ports[key]?.name || key
    const from=row.from==='keys'||row.from==='panel'?name(row.from)+' #'+row.via[0]:name(row.from)
    const to=row.to==='pads' && row.gen?'Pads #'+row.gen:name(row.to)
    div.className=(row.kind==='received'?row.from:'event')
    div.title='Row '+row.row+(row.seq?' · MIDI '+row.seq:'')+(row.via?' · via '+row.via.join(' → '):'')
    for (const value of [from || row.role || 'Room', to || (row.gen?'#'+row.gen:'—'), hex || row.cable || '—',info]) {
      const cell=document.createElement('span')
      cell.textContent=value
      div.append(cell)
    }
    fragment.append(div)
  }
  $('log').replaceChildren(fragment)
}
function log(entry) {
  appendTrace(trace,entry)
  if (!dirty) {
    dirty=true
    setTimeout(drawTrace,40)
  }
}

function latch(value) {
  latched=value
  $('hold').setAttribute('aria-pressed',String(value))
  text('hold',value?'Release chord':'Hold chord')
}
function ledState() {
  const seen=new Set([...lamps.values()].map(l=>l.pad))
  for (const pad of rendered) {
    if (seen.has(pad)) continue
    midi.write([150,pad,0])
    rendered.delete(pad)
  }
  for (const pad of seen) {
    if (rendered.has(pad)) continue
    midi.write([150,pad,21])
    rendered.add(pad)
  }
  text('lights',seen.size+(seen.size===1?' note light':' note lights'))
}
function showLevel(n) {
  text('level',n)
  $('slider').value=n
  Array.from($('meter').children).forEach((el,i)=>{
    const active=n>=steps[i] && n>0
    el.classList.toggle('on',active)
    midi.write([150,32+i,active?9:0])
  })
}
function enabled(id,value) { $(id).disabled=!value }
function display() {
  const peers=online?.peers || []
  const live=new Set(peers.map(p=>p.gen))
  const count=peers.filter(p=>p.role==='controller').length
  const seq=peers.some(p=>p.role==='sequencer'), synth=peers.some(p=>p.role==='synth')
  const paused=!!online?.paused
  const ready=!!online && !paused
  const needsSession=secondary && !(seq&&synth)
  $('open').href=needsSession?'./'+fragment:surfaceURL
  text('open',needsSession?'Open session ↗':'Open surface ↗')
  $('status').classList.toggle('on',!!online)
  text('surfaces',count+(count===1?' surface':' surfaces'))
  $('seq').classList.toggle('on',seq)
  $('syn').classList.toggle('on',synth)
  text('panic',paused?'Resume':'Panic')
  $('panic').classList.toggle('paused',paused)
  enabled('panic',!!online)
  enabled('connection',plugged)
  text('connection',connected?'Disconnect':'Reconnect')
  enabled('delay',!!online)
  if (online) $('delay').value=online.delay
  $('missing').hidden=!online || (seq && synth)
  for (const id of ['phrase','studio','hold']) enabled(id,ready)
  for (const id of ['less','more','slider']) enabled(id,ready && synth)
  for (const b of $('meter').children) b.disabled=!ready || !synth
  apc.inert=!ready
  if (online) text('status',paused?'Panic held':'Surface #'+gen+' connected')
  if (!ready) {
    latch(false)
    lamps.clear()
    apc.releaseAll()
  }
  if (!online) {
    shownVersion=-1
    text('level','—')
    text('writer','Awaiting connection')
    for (const b of $('meter').children) b.classList.remove('on')
    apc.clearLeds()
  }
  for (const [id,lamp] of lamps) {
    if (lamp.via.some(g=>!live.has(g))) lamps.delete(id)
  }
  ledState()
  if (online && shownVersion!==online.version) {
    shownVersion=online.version
    midi.write(levelWrite(online.level))
    text('writer',online.editor?'Revision '+online.version+' · Surface #'+online.editor:'Initial setting')
  }
  for (const [cable,button] of cableButtons) {
    const active=online?.cables.includes(cable)
    const both=cable.split('>').every(id=>peers.some(p=>p.role===ports[id].role))
    button.disabled=!online
    button.setAttribute('aria-pressed',String(!!active))
    button.querySelector('b').textContent=!active?'Off':!both?'Pending':cable==='play>capture'?'Guarded':'Active'
  }
}

const link=connect('controller',{
  joined(id,entries) { gen=id; trace=entries; warn(''); drawTrace() },
  state(state) { online=state; audio.update(state); display() },
  play(frame) { audio.play(frame) },
  latency(ms) { serverRTT.textContent=Math.round(ms)+' ms RTT' },
  rejected() { connected=false; display() },
  offline(reason) {
    online=null
    audio.update(null)
    if (hosted) serverRTT.textContent='Offline'
    text('status',plugged?reason:'Controller unplugged')
    display()
  },
  midi({bytes,via}) {
    const [,pad,n]=bytes, id=via.join('/')+':'+pad
    if (n) lamps.set(id,{via,pad})
    else lamps.delete(id)
    ledState()
  },
  error:warn,trace:log
})
const controller=virtualAPC(apc,showLevel)
const midi=bindWebMIDI(controller.access,controller.ids,{
  attach(){ if(connected) link.join() },
  detach(){ link.leave() },
  input(event){sendNotes([event])},
  reflection(){ text('blocked',++blocked+' blocked') },
  error:warn
})
// A second Session URL should join as a surface, never replace a running synth.
function surfaceOnly() {
  if (stage) {
    // Both endpoints can be refused in the same turn. Retire them together
    // and keep the live controller without navigating or replaying a join.
    stage.leave()
    stage=null
    history.replaceState(null,'',surfaceURL)
  }
  secondary=true
  $('session').hidden=true
  document.title='Remote surface · Virtual Rig · miniMIDI'
  text('subtitle','Remote surface · WebSocket')
  display()
}
let stage=secondary ? null : workstation(warn,surfaceOnly)
if (secondary) surfaceOnly()
else $('session').hidden=false
$('copy').onclick=async()=>{
  const url=new URL(surfaceURL,location.href).href
  try { await navigator.clipboard.writeText(url); warn(hosted?'Surface link copied. Share it with a signed-in player.':'Surface link copied. Open it in another local browser.') }
  catch { warn('Surface link · '+url) }
}
$('connection').onclick=()=>{
  connected=!connected
  if (connected) link.join()
  else link.leave()
  display()
}
$('plug').onclick=()=>{
  plugged=!plugged
  text('plug',plugged?'Unplug':'Plug in')
  controller.plug(plugged)
  display()
}
$('delay').onchange=()=>link.delay(+$('delay').value)
$('mirror').onchange=()=>controller.reflect($('mirror').checked)
$('phrase').onclick=()=>sendNotes(scheduled(phrase,clock()+50))
$('studio').onclick=()=>sendNotes(scheduled(studio,clock()+50))
$('hold').onclick=()=>{
  latch(!latched)
  const due=clock()
  sendNotes([60,64,67].map(n=>({bytes:note(n,latched),due})))
}
$('slider').oninput=e=>controller.input(true,[176,7,+e.target.value])
$('less').onclick=()=>controller.input(true,[176,48,127])
$('more').onclick=()=>controller.input(true,[176,48,1])
$('panic').onclick=()=>link.panic()
$('save').onclick=()=>{
  const a=document.createElement('a')
  a.href=URL.createObjectURL(new Blob([JSON.stringify(trace,null,2)],{type:'application/json'}))
  a.download='minimidi-r11.json'
  a.click()
  setTimeout(()=>URL.revokeObjectURL(a.href),1000)
}
window.addEventListener('pagehide',()=>{
  stage?.leave()
  midi.close()
  link.leave()
})
window.addEventListener('pageshow',e=>{ if(e.persisted) location.reload() })
stage?.join()
display()
