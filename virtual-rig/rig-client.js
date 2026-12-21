import { soundToggle } from './three/sound.js'
import { phrase } from './three/phrase.js'
import { createApcControls } from './apc-controls.js'
import { bank } from './lib/bank.js'
import { inputs, slots, clock, stripName } from './model.js'
import { diagrams } from './wiring.js'
import { createRecorder } from './recorder.js'
import { titles, view } from './views.js'

const $ = selector => document.querySelector(selector)
const $$ = selector => document.querySelectorAll(selector)
const page = document.body.dataset.page
const query = new URLSearchParams(location.search)
let player = query.get('id')
let self, rig, topology, port, context, node, ownsSound = false
let apc, wiring, noticeTimer, ready = false, frozen = false
const recording = page==='mixer' ? createRecorder(()=>node?.port) : null
const notes = new Map()
const traces = []
const post = m => port?.postMessage(m)
const message = (text,sticky=false) => {
  const box = $('#notice')
  box.hidden = false
  box.textContent = text
  clearTimeout(noticeTimer)
  if (!sticky) noticeTimer = setTimeout(()=>box.hidden = true, 4300)
}
const meterBars = values => {
  for (const el of $$('[data-meter]')) {
    const peak = values[el.dataset.meter] || 0
    el.style.setProperty('--peak', Math.sqrt(peak / 32768))
    el.classList.toggle('clip', peak === 32768)
  }
  window.scoreRig?.levels(values)
}

let previewPending = false
function audioControls(enabled) {
  const elsewhere = rig?.owner && rig.owner !== self
  $('#moveAudio').hidden = !enabled || !elsewhere
  $('#previewPhrase').hidden = !enabled || !rig || !!elsewhere
}
const sound = soundToggle({
  changed:audioControls,
  // Editing or playing in a second tab must not take audio from the mixer.
  wake:()=>!rig?.owner,
  options:{sampleRate:48000},
  warn:text=>message(text,true),
  async start({context:ctx, output, current}) {
    const [module] = await Promise.all([
      fetch('./lib/audio.wasm').then(r=>r.arrayBuffer()).then(WebAssembly.compile),
      ctx.audioWorklet.addModule('./audio.js')
    ])
    if (!current()) return
    context = ctx
    node = new AudioWorkletNode(ctx,'studio',{numberOfInputs:0,outputChannelCount:[2],processorOptions:{module}})
    node.port.onmessage = ({data}) => {
      if (!current() || !ownsSound) return
      if (data.type === 'pcm') recording?.receive(data)
      else post(data)
    }
    node.onprocessorerror = () => {
      if (!current()) return
      sound.mute()
      message('Audio stopped. Play again to reload the rack.',true)
    }
    node.connect(output)
    post({type:'audio'})
  },
  stop() {
    if (node) post({type:'silent'})
    recording?.detach()
    node?.disconnect()
    node = context = undefined
    ownsSound = false
    previewPending = false
  }
})
// Keep the first note behind worklet startup. Other tabs can keep playing
// through an existing monitor without starting a second one.
function perform(m) {
  if (rig?.panic && m.type==='preview' && m.bytes[0]===144)
    message('Press Resume to hear new notes.')
  if (sound.active && !node) sound.ready.then(()=>post(m))
  else post(m)
}
$('#listen').addEventListener('click',e=>{
  if (sound.active && e.detail) $('#apc')?.focus({preventScroll:true})
})
// Audition the actual player or Keys destinations in the running worklet.
// Source 10 is separate from tracks 1–8 and the live tab sources (12+).
$('#moveAudio').onclick = sound.activate
$('#previewPhrase').onclick = () => {
  if (rig.panic) return
  if (ownsSound) previewPhrase()
  else {
    sound.activate()
    previewPending = sound.active
  }
}
function previewPhrase() {
  const at = Math.ceil(context.currentTime * 48000) + 960
  let sent = false
  rig.players.forEach((p,index)=>{
    if (!p || (player ? p.id!==player : !(p.sources & 1))) return
    sent = true
    const kind = bank[p.kind].key
    for (const {offset,bytes} of phrase) {
      const event = {type:'midi', id:p.id, index, frame:at+48*offset, source:10,
        bytes:kind==='kit'?[bytes[0],36+bytes[1]-60,bytes[2]]:bytes, inlet:1}
      node.port.postMessage(event)
      if (kind==='strum') node.port.postMessage({...event,inlet:2})
    }
  })
  if (!sent) message('Connect Keys to a player in Patchbay to hear the preview.')
}
$('#allOff').onclick = () => post({type:rig?.panic ? 'resume' : 'panic'})

function syncAudio() {
  if (self === rig.owner && node) {
    ownsSound = true
    node.port.postMessage({type:'state',rig})
    if (previewPending && !rig.panic) previewPhrase()
    previewPending = false
  } else if (ownsSound) sound.mute()
  const owner = rig.tabs.find(t=>t.id===rig.owner)
  const name = owner?.page === 'synth' ? 'Player' : titles[owner?.page]
  recording?.enable(ownsSound)
  $('#listen').disabled = false
  audioControls(sound.enabled)
  $('#previewPhrase').disabled = rig.panic
  $('#host').textContent = owner && !ownsSound ? 'Audio in ' + name : ''
  $('#host').classList.toggle('live',!!owner && !ownsSound)
  if (!owner) meterBars(Array(9).fill(0))
}

const pressed = (el,state) => el.setAttribute('aria-pressed',String(!!state))
function trace(m) {
  apc?.trace(m)
  if (page !== 'patchbay' || frozen) return
  const src = m.direct ? 'Preview' : inputs[m.input]
  const hex = m.bytes.map(v => v.toString(16).padStart(2,'0')).join(' ').toUpperCase()
  const time = new Date(m.due).toISOString().slice(11,23)
  traces.unshift(time+'  '+src.padEnd(8)+'  '+hex+'  →  '+(m.targets.map(i => slots[i]).join(' ') || '—'))
  traces.length = Math.min(7,traces.length)
  $('#trace').textContent = traces.join('\n')
}

function show() {
  syncAudio()
  $('#allOff').textContent = rig.panic ? 'Resume' : 'Panic'
  $('#allOff').title = rig.panic ? 'Accept new notes' : 'Stop the sequencer and silence every player'
  pressed($('#allOff'),rig.panic)
  if (page === 'sequencer') {
    window.scoreRig?.update(rig)
    const duplicate = rig.score && rig.score !== self
    if (duplicate) message('The sequencer is already open. Close its other tab to use this editor.',true)
    else if (document.querySelector('main').inert) $('#notice').hidden = true
    document.querySelector('main').inert = !!duplicate
    if (ready && !rig.score) post({type:'ready'})
    return
  }
  // Editing another instrument must not remount a held keyboard.
  const current = page==='synth' && rig.players.find(p=>p && p.id===player)
  const shape = JSON.stringify(current ? [player,current.kind] : rig.players.map(p=>p && [p.id,p.kind]))
  if (topology !== shape) {
    const template = document.createElement('template')
    template.innerHTML = view(page,rig,player)
    if ($('#apc')) {
      // Moving the custom element would release held keys and wipe its LEDs.
      $('.toggles').replaceWith(template.content.querySelector('.toggles'))
    } else {
      release()
      $('#rig').replaceChildren(template.content)
      if (page === 'apc') apc = createApcControls($('#apc'),{post,perform,message})
      if (page === 'patchbay') wiring = diagrams(rig,wiring?.visible)
      if (recording) $('.console').before(recording.panel)
    }
    topology = shape
    if ($('#trace') && traces.length) $('#trace').textContent = traces.join('\n')
    if ($('#freeze')) $('#freeze').textContent = frozen ? 'Resume' : 'Pause'
    if (page === 'synth' && player && !rig.players.some(p=>p?.id===player)) {
      message('This player was removed. Select another sound to continue.')
      history.replaceState(null,'','synth.html')
      player = null
    }
    if (page === 'synth' && player) {
      const row = rig.players.findIndex(p=>p?.id===player)
      document.title = slots[row]+' '+stripName(rig,row)+' · Virtual Rig'
    }
  }
  if ($('#tabcount')) $('#tabcount').textContent = rig.tabs.length + (rig.tabs.length===1 ? ' tab' : ' tabs') + ' connected'
  if ($('#openScore')) $('#openScore').hidden = !!rig.score
  for (const b of $$('[data-transport]')) {
    b.hidden = !rig.score
    if (b.dataset.transport==='play') b.textContent = rig.playing ? 'Ⅱ Pause' : '▶ Play'
  }
  for (const el of $$('[data-online]'))
    el.classList.toggle('connected',rig.tabs.some(t=>t.page===el.dataset.online))
  for (const el of $$('[data-sources]')) {
    const p = rig.players[el.dataset.sources]
    const src = inputs.filter((_,k)=>p.sources & (1<<k)).join(' · ')
    el.textContent = src || 'No MIDI cables'
    el.title = src
  }
  for (const el of $$('[data-input]'))
    pressed(el,rig.players[el.dataset.row].sources & (1<<el.dataset.input))
  for (const el of $$('[data-capture]')) pressed(el,rig.capture)
  for (const el of $$('[data-mix]')) {
    const {row,cc,bus,mix} = el.dataset
    const value = mix==='master' ? rig.master : mix==='knob' ? rig.players[row].cc[cc] : rig.strips[row][mix]
    if (el.tagName === 'BUTTON') pressed(el, mix==='routes' ? value & (1<<bus) : value)
    else {
      el.value = value
      if (el.type==='range') el.parentNode.querySelector('output').textContent = mix==='pan' ?
        (value===64 ? 'C' : (value<64?'L':'R')+Math.abs(value-64)) : value
    }
  }
  wiring?.redraw()
  apc?.update(rig)
}

function control(el) {
  const {mix:key,row,cc,bus} = el.dataset
  const id = rig.players[row]?.id, value = +(bus ?? el.value)
  if (key === 'master') post({type:'master',value})
  else if (key === 'knob') post({type:'knob',id,cc:+cc,value})
  else post({type:'channel',key,row:+row,id,value})
}
function play(key,on) {
  if (on === notes.has(key)) return
  if (on) notes.set(key,player)
  const id = notes.get(key)
  perform({type:'preview',id,bytes:[on?144:128,key,on?100:0]})
  if (!on) notes.delete(key)
  $('[data-key="'+key+'"]')?.classList.toggle('held',on)
}
function release() {
  for (const key of notes.keys()) play(key,false)
  apc?.release()
}
window.addEventListener('blur',release)
document.addEventListener('visibilitychange',()=> { if (document.hidden) release() })

document.addEventListener('click',e=>{
  const b = e.target.closest('.rig button')
  if (!b) return
  const d = b.dataset
  if (d.mix) control(b)
  if (d.transport) perform({type:'transport',op:d.transport})
  if ('capture' in d) post({type:'capture'})
  if (d.input) post({type:'input',id:rig.players[d.row].id,input:+d.input})
  if (d.preview) {
    const p = rig.players[d.preview]
    const n = bank[p.kind].key==='kit' ? 36 : 60
    perform({type:'preview',id:p.id,bytes:[144,n,108]})
    perform({type:'preview',id:p.id,bytes:[128,n,0],due:clock()+360})
  }
  if (d.remove) {
    const p = rig.players[d.remove]
    if (confirm('Remove '+bank[p.kind].name+' and its cables from the rig?')) post({type:'remove',id:p.id})
  }
  if ('zero' in d || 'unity' in d) post({type:'master',value:'zero' in d?0:100})
  if (b.id === 'freeze') b.textContent = (frozen = !frozen) ? 'Resume' : 'Pause'
})
document.addEventListener('input',e=>{ if (e.target.dataset.mix) control(e.target) })
document.addEventListener('change',e=>{
  if (e.target.id==='program') {
    release()
    post({type:'program',id:player,kind:+e.target.value})
  }
})
document.addEventListener('pointerdown',e=>{
  const b = e.target.closest('.rig [data-key]')
  if (!b) return
  b.setPointerCapture(e.pointerId)
  play(+b.dataset.key,true)
})
document.addEventListener('lostpointercapture',e=>{
  if (e.target.dataset.key && page==='synth') play(+e.target.dataset.key,false)
})
for (const type of ['keydown','keyup']) document.addEventListener(type,e=>{
  if (page!=='synth' || !player || e.repeat || e.altKey || e.ctrlKey || e.metaKey || e.target.matches('select,input:not([type=range])')) return
  const index = 'awsedftgyhujkolp;'.indexOf(e.key.toLowerCase())
  const b = e.target.dataset.key && [' ','Enter'].includes(e.key) ? e.target : $$('.rig [data-key]')[index]
  if (!b) return
  e.preventDefault()
  play(+b.dataset.key,type==='keydown')
})

function receive({data:m}) {
  switch (m.type) {
    case 'welcome': {
      self = m.id
      if (page==='synth' && query.has('new')) {
        const kind = bank.findIndex(p=>p.key===query.get('new'))
        if (kind >= 0) post({type:'add',kind})
        else message('Unknown program. Choose a player below.')
      }
      break
    }
    case 'created':
      player = m.id
      history.replaceState(null,'',player ? 'synth.html?id='+player : 'synth.html')
      if (!player) message('All five strips are in use. Change a program or remove a player.')
      break
    case 'state': rig = m.rig; show(); break
    case 'notice': message(m.message); break
    case 'trace': trace(m); break
    case 'pad': apc?.light(m.note,m.on); break
    case 'levels': meterBars(m.peaks); break
    case 'midi':
      if (node) node.port.postMessage({...m,frame:Math.round((context.currentTime + Math.max(0,m.due-clock())/1000)*48000)})
      break
    case 'release':
      if (ownsSound) node.port.postMessage(m)
      if (self===rig.score) window.scoreRig.release(m.source)
      break
    case 'panic':
      release()
      apc?.panic()
      if (node) node.port.postMessage(m)
      if (self===rig.score) window.scoreRig.panic()
      break
    case 'transport': window.scoreRig.command(m.op); break
    case 'scene':
      window.scoreRig.scene(m.scene)
      break
    case 'tick':
      window.scoreRig.tick()
      if (m.snapshot) post({type:'scoreView',view:window.scoreRig.snapshot()})
      post({type:'pong'})
      break
    case 'scoreView': apc?.snapshot(m); break
    case 'scoreEdit': {
      const ok = window.scoreRig.edit(m.action)
      post({type:'scoreView',view:window.scoreRig.snapshot(),rejected:ok ? 0 : m.from})
      break
    }
    case 'record': window.scoreRig.input(m); break
    case 'ping': post({type:'alive'}); break
  }
}

function connect() {
  try {
    const worker = new SharedWorker(new URL('./session.js',import.meta.url),{type:'module',name:'miniMIDI.rig.v2'})
    port = worker.port
    port.onmessage = receive
    worker.onerror = () => message('Could not start the shared rig. Reload all rig tabs.',true)
    post({type:'join',page,player})
    if (page==='sequencer') {
      window.rigPost = m => {
        if (m.type==='ready') ready = true
        if (!ready) return
        if (sound.active && !node && m.type==='track') sound.ready.then(()=>post(m))
        else post(m)
      }
      if (window.scoreRig) window.rigPost({type:'ready'})
    }
  } catch {
    message('SharedWorker is unavailable. Use a desktop browser on localhost or HTTPS.',true)
  }
}
// Keep Sequencer shortcuts from consuming Enter or Space in the header.
if (page==='sequencer') document.addEventListener('keydown',e=>{
  if (e.target.closest('.rigbar') || (rig?.score && rig.score !== self)) e.stopPropagation()
},true)
addEventListener('pagehide',()=>{
  release()
  post({type:'bye'})
  port?.close()
  port = undefined
  sound.mute()
})
addEventListener('pageshow',e=>{ if (e.persisted) location.reload() })
connect()
