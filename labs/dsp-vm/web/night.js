import { Night } from './night-engine.js'
import { wav } from './audio.js'

const el = id => document.getElementById(id)
const data = JSON.parse(el('takes').textContent)
const pcs = [3,0,1,2]
const names = ['Soft Keys','Reed','Halo','Pocket']
const labels = ['Built-in sine','SoundFont','Decent Sampler','DS · 8 hits']
const tones = ['#89edc4','#ffbf78','#c7aeff','#8dcaff']
const letters = 'awsedftgyhujk'
const kit = [36,38,42,46,39,41,45,49]
const drums = ['Kick','Snare','Hat','Open','Clap','Low','High','Ride']
const whites = [0,2,4,5,7,9,11,12]
const keys = new Map()
const pressed = (id,on) => el(id).setAttribute('aria-pressed',String(!!on))
const audioRate = 48000
let module, preview, offline, ac, node, starting, queue = []
let wet = false, latch = false, space = false, errorText = ''
let clip, url, track, waveform, parts, raf
let kitMode

function drawKeyboard() {
  // Map a fast "4, A" to the kick even before the next audio meter arrives.
  const selected = preview.state()[0]
  const pads = selected === 2
  el('piano').style.setProperty('--tone',tones[pcs.indexOf(selected)])
  if (kitMode === pads) return
  kitMode = pads
  el('piano').replaceChildren()
  for (let i=0;i<letters.length;i++) {
    const j = whites.indexOf(i)
    if (pads && j<0) continue
    const key = document.createElement('button')
    key.dataset.code = letters[i]
    key.dataset.key = pads ? kit[j] : 60+i
    key.style.setProperty('--x',(j>=0 ? j*12.5 : whites.indexOf(i-1)*12.5+8.6)+'%')
    key.className = pads ? 'drum' : j<0 ? 'black' : 'white'
    key.textContent = letters[i].toUpperCase()
    if (pads) key.prepend(Object.assign(document.createElement('span'),{textContent:drums[j]}))
    key.setAttribute('aria-label',(pads ? drums[j] : 'MIDI '+key.dataset.key)+' · '+letters[i].toUpperCase())
    key.addEventListener('pointerdown',e=>{
      e.preventDefault()
      key.setPointerCapture(e.pointerId)
      strike('p'+e.pointerId,key)
    })
    key.addEventListener('keydown',e=>{
      if (e.code==='Enter' && !e.repeat) {e.preventDefault(); strike('enter',key)}
    })
    el('piano').append(key)
  }
}
function live(m) {
  const selected = m[0]
  drawKeyboard()
  for (let i=0;i<4;i++) {
    const b = el('programs').children[i]
    const available = !i || (m[1] & (1<<pcs[i]))
    b.classList.toggle('missing',!available)
    b.setAttribute('aria-pressed',String(pcs[i]===selected))
    b.querySelector('em').textContent = available ? labels[i] : 'Offline'
    b.querySelectorAll('b').forEach((lamp,n)=>lamp.classList.toggle('on',n<m[2+i]))
  }
  const voices = m[2]+m[3]+m[4]+m[5]
  const detail = m[17]===0 ? 'No card' : m[17]===2 ? 'Chime.wav missing' : 'NIGHT 8'
  el('what').textContent = errorText || detail+' · '+names[pcs.indexOf(selected)]+' · '+voices+' live'+(m[12] ? ' · '+m[12]+' fallback' : '')
  el('what').classList.toggle('warn',!!errorText || m[17]!==1)
  el('cache').textContent = (m[1] ? '6,140 B primed' : '0 B primed')+' · '+Math.ceil(m[8]/1024)+' KiB read'
}
function command(status,a=0,b=0) {
  const cmd = [status,a,b,1]
  if (status!==144 && status!==128) {
    preview.w.send(...cmd)
    if (!node) live(preview.state())
    else if (status===192 || status===256) drawKeyboard()
  }
  if (node) node.port.postMessage(cmd)
  else if (starting) queue.push(cmd)
}
function enable() {
  if (ac) { if (ac.state!=='running') ac.resume(); return }
  if (starting) return
  errorText = ''
  // Snapshot the controls. Queue only gestures made as the worklet loads.
  const state = preview.state()
  const card = state[1] ? 1 : state[17]
  queue = [[192,state[0],0,1],[257,+wet,0,1],[176,64,(space||latch)?127:0,1]]
  if (card!==state[17]) queue.unshift([256,state[17],0,1])
  starting = (async()=>{
    ac = new AudioContext({sampleRate:audioRate,latencyHint:'interactive'})
    if (!ac.audioWorklet || ac.sampleRate!==audioRate) throw Error('A secure 48 kHz audio context is required')
    await ac.resume()
    await ac.audioWorklet.addModule(new URL('./night-processor.js',import.meta.url))
    node = new AudioWorkletNode(ac,'night-keys',{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[2],
      processorOptions:{module,card,commands:queue}})
    queue=[]
    node.port.onmessage = event=>live(event.data)
    const gain = ac.createGain()
    gain.gain.value=.36
    node.connect(gain).connect(labSound.output(ac))
  })().catch(error=>{
    console.error(error)
    errorText='Live keys need Web Audio over HTTPS. Replay is still available.'
    if (ac) ac.close()
    ac=node=starting=null
    queue=[]
    keys.clear()
    light()
    live(preview.state())
  })
}
function light() {
  for (const b of el('piano').children)
    b.classList.toggle('hit',[...keys.values()].includes(+b.dataset.key))
}
function strike(id,key) {
  if (!key || keys.has(id)) return
  pause()
  enable()
  const note = +key.dataset.key
  keys.set(id,note)
  command(144,note,+el('velocity').value)
  light()
}
function lift(id) {
  if (!keys.has(id)) return
  command(128,keys.get(id))
  keys.delete(id)
  light()
}
function pedal() {
  pressed('sustain',space||latch)
  command(176,64,space||latch ? 127 : 0)
}
function panic() {
  keys.clear()
  latch=space=false
  pressed('sustain',false)
  command(255)
  light()
}
function choose(i) {
  command(192,pcs[i])
}
function bind() {
  for(let i=0;i<4;i++) {
    const card=document.createElement('button')
    card.className='patch'
    card.style.setProperty('--tone',tones[i])
    card.innerHTML='<strong>'+names[i]+'</strong><kbd>'+(i+1)+'</kbd><em></em><i>'+'<b></b>'.repeat(i?6:8)+'</i>'
    card.onclick=()=>choose(i)
    el('programs').append(card)
  }
  el('velocity').oninput=e=>el('force').value=e.target.value
  el('card').onchange=e=>{command(256,+e.target.value);e.target.blur()}
  el('sustain').onclick=()=>{latch=!latch;pedal()}
  el('panic').onclick=()=>{panic();pause()}
  el('ember').onclick=()=>{wet=!wet;pressed('ember',wet);command(257,+wet)}
  for(const name of ['pointerup','pointercancel']) window.addEventListener(name,e=>lift('p'+e.pointerId))
  window.addEventListener('keydown',e=>{
    if (e.altKey||e.ctrlKey||e.metaKey||e.target.matches('select,textarea,[contenteditable=true]')) return
    const key=e.key.toLowerCase()
    if (e.code==='Space') {e.preventDefault(); if (!space) {space=true;pedal()}}
    if (e.repeat) return
    if (/^[1234]$/.test(key)) choose(+key-1)
    if (key.length===1 && letters.includes(key)) strike(key,el('piano').querySelector('[data-code="'+key+'"]'))
    if (e.code==='Escape') {panic();pause()}
  })
  window.addEventListener('keyup',e=>{
    if(e.code==='Space') {space=false;pedal()}
    lift(e.key.toLowerCase())
  })
  window.addEventListener('blur',()=>{if (keys.size || latch || space) panic()})
  document.addEventListener('visibilitychange',()=>{if(document.hidden){panic();pause()}})
}

function draw() {
  const canvas=el('scope'), g=canvas.getContext('2d')
  const w=Math.round(canvas.clientWidth*devicePixelRatio)
  const h=156
  canvas.width=w
  canvas.height=h*devicePixelRatio
  g.scale(1,devicePixelRatio)
  const peak=Math.max(1,track.peak)
  for(let i=0;i<5;i++){
    const y=i?66+(i-1)*22.5:0
    g.fillStyle='#293038'
    g.fillRect(0,i?y+20:32,w,1)
    g.fillStyle=i?tones[i-1]:'#e3e3ed'
    for(let x=0;x<w;x++){
      const n=i?parts.length:waveform.length
      let min=0,max=0
      for(let j=Math.floor(x*n/w);j<Math.ceil((x+1)*n/w);j++){
        const s=i?parts[j][i-1]:waveform[j]/peak
        min=Math.min(min,s)
        max=Math.max(max,s)
      }
      if (!i) g.fillRect(x,32-30*max,1,Math.max(1,(max-min)*30))
      else if (max) g.fillRect(x,y+20,1,-Math.min(18,4+max*2))
    }
  }
}
function position(t) {
  const frame=Math.min(track.frames,Math.round(t*audioRate))
  el('cursor').style.left=frame/track.frames*100+'%'
  el('seek').value=frame
  el('clock').textContent=t.toFixed(2)+' / '+(track.frames/audioRate).toFixed(2)+' s'
}
function pause() {
  cancelAnimationFrame(raf)
  if (clip) clip.pause()
  el('play').textContent='▶ Listen'
}
async function listen() {
  if (!clip.paused) {pause();return}
  panic()
  if (clip.ended || clip.currentTime>=track.frames/audioRate) clip.currentTime=0
  const playing=clip
  try { await playing.play() }
  catch {
    if (playing===clip) el('caption').textContent='Playback unavailable. Save the WAV to hear the render.'
    return
  }
  if(playing!==clip || playing.paused) return
  el('play').textContent='Ⅱ Pause'
  const move=()=>{
    position(playing.currentTime)
    if(!playing.paused) raf=requestAnimationFrame(move)
  }
  move()
}
function render(name) {
  pause()
  if (url) URL.revokeObjectURL(url)
  track=data.find(t=>t.name===name)
  el('take').value=name
  for(const b of el('compare').children) b.setAttribute('aria-pressed',String(b.value===name))
  const {w}=offline
  w.boot(track.card,track.wet)
  waveform=new Int16Array(track.frames)
  const right=new Int16Array(track.frames)
  parts=[]
  let e=0,hash=2166136261
  for(let f=0;f<track.frames;f+=64) {
    while (track.events[e]?.[0]===f) w.send(...track.events[e++].slice(1))
    waveform.set(offline.block(),f)
    right.set(offline.right,f)
    parts.push(offline.state().slice(2,6))
    for (let i=f;i<f+64;i++) hash=Math.imul(hash^(waveform[i]&65535),16777619)>>>0
  }
  const m=offline.state()
  if(hash!==parseInt(track.hash,16)) throw Error('Native reference mismatch on '+name)
  const notes={
    handoff:'Keep D and A ringing through the switches. Reed and Halo both join on A before the pedal lifts.',
    night:'The original eight bars from mMedia. Reed starts in D minor, Halo answers and Pocket keeps time.',
    'chime-lost':'Halo loses its WAV during a tail read. Reed keeps playing. Soft Keys covers the next strike until Halo is selected again.',
    'card-out':'The card disappears at 0.34 s. Soft Keys takes over. Reconnecting the card leaves your sound alone until the next selection.',
    pressure:'Ten Soft Keys strikes, eight Reed strikes and a bell. Eight sine voices and six sample layers share the last chord.',
    unison:'Eight A notes start together at maximum velocity. The built-in voice needs no sample memory.',
    missing:'Chime.wav is missing at startup. The first A is Soft Keys. Repair the pack and select Halo for the second A.',
    changed:'One byte in Chime.wav changed. Validation rejects the bank. Hear the same A before and after repair.',
    absent:'No card at startup. Soft Keys plays the first A, then Halo plays it again after insertion.'
  }
  el('caption').textContent=(notes[name.replace('-fx','')]||'Four ascending notes, then one chord at the same velocities on each instrument.')+
    (track.wet?' Ember is on.':'')
  el('report').textContent=m[9]+' peak voices · '+m[14]+' starved blocks · '+m[15]+' clips · '+track.hash
  url=URL.createObjectURL(wav([waveform,right],audioRate,true))
  clip=labSound.media(new Audio(url))
  clip.volume=.45
  clip.onended=()=>{pause();position(track.frames/audioRate)}
  el('save').href=url
  el('save').download='Night-'+name+'.wav'
  el('seek').max=track.frames
  draw()
  position(0)
}
async function run() {
  const response=await fetch(new URL('./r76.wasm',import.meta.url))
  if (!response.ok) throw Error('Instrument unavailable')
  module=await WebAssembly.compile(await response.arrayBuffer())
  preview=new Night(module)
  preview.w.boot(1,0)
  offline=new Night(module)
  bind()
  live(preview.state())
  el('take').onchange=e=>{render(e.target.value); e.target.blur()}
  el('play').onclick=listen
  for (const b of el('compare').children) b.onclick=()=>{render(b.value);listen()}
  el('seek').oninput=e=>position(clip.currentTime=+e.target.value/audioRate)
  el('track').onclick=e=>{
    const rect=el('track').getBoundingClientRect()
    position(clip.currentTime=track.frames/audioRate*(e.clientX-rect.left)/rect.width)
  }
  render('handoff')
  new ResizeObserver(draw).observe(el('track'))
  document.querySelector('main').inert=false
}
run().catch(e=>{el('what').textContent=e.message;throw e})
