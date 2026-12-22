const $ = id => document.getElementById(id)
const rate = 48000, frames = 5*rate
const drums = ['Kick','Snare','Hat','Rim','Tom','Bell','Wood','Crash']
const notes = [60,62,64,65,67,69,71,72]
const letters = 'asdfghjk12345678'
const pads = [], held = new Map()
let bank=2,velocity=96,strip=2,sustain=false
let module, preview, track, context, master, node, setup, source, start, animation
let commands = [], draws
const settings = () => [bank,+$('body').value,+$('tone').value,+$('send').value]
const info = message => $('status').textContent=message
const state = (button,on) => button.setAttribute('aria-pressed',String(on))
function contextForPlay() {
  if (!context) {
    context=new AudioContext({sampleRate:rate,latencyHint:'interactive'})
    master=context.createGain()
    master.gain.value=.65
    master.connect(labSound.output(context))
  }
  if(context.state!=='running') context.resume().catch(()=>info('Press Play to resume audio'))
  return context
}
function buffer(pcm) {
  const b=context.createBuffer(2,pcm.length/2,rate)
  const l=b.getChannelData(0),r=b.getChannelData(1)
  for(let i=0;i<l.length;i++){l[i]=pcm[2*i]/32768;r[i]=pcm[2*i+1]/32768}
  return b
}
function stopTrack() {
  cancelAnimationFrame(animation)
  if (source) {
    source.onended=null
    source.stop()
    source.disconnect()
    source=null
  }
  $('cursor').hidden=true
  $('play').textContent='▶ Play take'
}
function stopAll() {
  stopTrack()
  held.clear()
  for (const pad of pads) pad.classList.remove('active')
  sustain=false
  state($('pedal'),false)
  commands=[]
  shortTap(['stop'])
  node?.port.postMessage(['stop'])
  info('Stopped')
}
function play() {
  const playing=!!source
  stopAll()
  if(playing) return
  const ac=contextForPlay()
  source=ac.createBufferSource()
  source.buffer=buffer(track)
  source.connect(master)
  source.onended=()=>{stopTrack(); info('Take complete')}
  start=ac.currentTime
  source.start()
  $('play').textContent='■ Stop take'
  info(labSound.enabled?'Playing two bars':'Sound off · following the take')
  const draw=()=>{
    $('cursor').hidden=false
    $('cursor').style.left=Math.min(100,(ac.currentTime-start)*20)+'%'
    animation=requestAnimationFrame(draw)
  }
  draw()
}
async function live() {
  try {
    const processor=$('processor').textContent
    await context.audioWorklet.addModule('data:text/javascript;charset=utf-8,'+encodeURIComponent(processor))
    node=new AudioWorkletNode(context,'reed-room',{numberOfInputs:0,numberOfOutputs:1,
      outputChannelCount:[2],processorOptions:{module,settings:settings()}})
    node.connect(master)
    node.onprocessorerror=()=>{ info('Audio stopped · reload to reconnect'); node=null; setup=null }
  } catch {
    // Direct file previews in browsers without worklets still use the same C++.
    setup=null
  }
  const backlog=commands
  commands=[]
  for(const cmd of backlog) node ? node.port.postMessage(cmd) : shortTap(cmd)
}
const shortSources=new Set()
function shortTap([action,t,k,v]) {
  if(action==='stop'){
    for(const src of shortSources) src.stop()
    shortSources.clear()
  }
  if(action!=='note'||!v) return
  const w=preview
  w.configure(...settings())
  w.key_event(t,k,v,0)
  const pcm=new Int16Array(2*rate)
  for(let i=0;i<rate;i+=48){
    if(i===16800 && t) w.key_event(t,k,0,0)
    pcm.set(new Int16Array(w.memory.buffer,w.process(48),96),2*i)
  }
  const s=context.createBufferSource()
  s.buffer=buffer(pcm)
  s.connect(master)
  shortSources.add(s)
  s.onended=()=>shortSources.delete(s)
  s.start()
  info('Short preview · live sustain needs Web Audio worklets')
}
function send(...cmd) {
  if(node) return node.port.postMessage(cmd)
  if(cmd[0]==='note' && cmd[3]) {
    const ac=contextForPlay()
    if(!ac.audioWorklet || ac.sampleRate!==rate) return shortTap(cmd)
    if(!setup) setup=live()
  }
  if(setup) commands.push(cmd)
}
function pedal(on) {
  sustain=on
  state($('pedal'),on)
  if(node||setup) send('pedal',+on)
}
function down(i,id) {
  if(held.has(id)) return
  stopTrack()
  contextForPlay()
  const t=i>=8?0:strip
  const key=t?notes[i]+(t===5?12:0):36+i-8
  if(!setup && !node && sustain && context.audioWorklet && context.sampleRate===rate) commands.push(['pedal',1])
  held.set(id,{t,key,i})
  pads[i].classList.add('active')
  info((t? (t===2?'Reed ':'Halo ')+pads[i].lastChild.textContent : drums[i-8])+' · '+velocity)
  send('note',t,key,velocity)
}
function up(id) {
  const hit=held.get(id)
  if(!hit) return
  const {t,key,i}=hit
  held.delete(id)
  const others=[...held.values()]
  if(!others.some(x=>x.i===i)) pads[i].classList.remove('active')
  if(t && !others.some(x=>x.t===t && x.key===key)) send('note',t,key,0)
}
function labels() {
  for(let i=0;i<16;i++){
    const name=i<8?'CDEFGABC'[i]+((strip===2?4:5)+(i===7?1:0)):drums[i-8]
    pads[i].lastChild.textContent=name
    pads[i].setAttribute('aria-label',name+' · '+letters[i].toUpperCase())
  }
  $('keys').classList.toggle('halo',strip===5)
}
function keyboard() {
  for(let i=0;i<16;i++){
    const b=document.createElement('button')
    b.innerHTML='<kbd>'+letters[i].toUpperCase()+'</kbd><span></span>'
    b.onpointerdown=e=>{
      if(e.button!==0) return
      b.setPointerCapture(e.pointerId)
      down(i,e.pointerId)
    }
    b.onpointerup=b.onpointercancel=b.onlostpointercapture=e=>up(e.pointerId)
    b.onclick=e=>{
      if(e.detail!==0) return
      const id=Symbol()
      down(i,id)
      setTimeout(()=>up(id),320)
    }
    $(i<8?'keys':'kit').appendChild(b)
    pads.push(b)
  }
  labels()
  window.addEventListener('keydown',e=>{
    if(e.key==='Escape'){ stopAll(); return }
    if(e.altKey||e.metaKey||e.ctrlKey||e.repeat||e.target.matches('select,input')) return
    if(e.code==='Space' && !e.target.matches('button,a,summary')){
      e.preventDefault()
      pedal(true)
      return
    }
    const i=letters.indexOf(e.key.toLowerCase())
    if(i>=0){ e.preventDefault();down(i,e.code) }
  })
  window.addEventListener('keyup',e=>{
    if(e.code==='Space' && !e.target.matches('button,a,summary')) pedal(false)
    up(e.code)
  })
}
function drawPlot() {
  if(!track) return
  const canvas=document.querySelector('canvas'), dpr=Math.min(devicePixelRatio,2)
  const width=canvas.width=canvas.clientWidth*dpr, height=canvas.height=canvas.clientHeight*dpr
  const pen=canvas.getContext('2d')
  pen.fillStyle='#283638'
  for(let i=1;i<10;i++) pen.fillRect(width*i/10,0,dpr,height)
  for(let ch=0;ch<2;ch++){
    const base=height*(ch ? .73 : .3)
    pen.fillStyle=ch?'#c3abff':'#83edc4'
    for(let i=0;i<width;i++){
      let lo=0,hi=0
      for(let f=Math.floor(frames*i/width);f<frames*(i+1)/width;f++){
        const s=track[2*f+ch]
        lo=Math.min(lo,s)
        hi=Math.max(hi,s)
      }
      const y=height/52000
      pen.fillRect(i,base-Math.min(.2*height,hi*y),1,Math.max(dpr,Math.min(.2*height,hi*y)-Math.max(-.2*height,lo*y)))
    }
  }
}
function crc32(pcm) {
  let n=-1
  for(const v of new Uint8Array(pcm.buffer)){
    n^=v
    for(let b=0;b<8;b++) n=(n>>>1)^((n&1)?0xedb88320:0)
  }
  return ((~n)>>>0).toString(16).padStart(8,'0')
}
function render() {
  clearTimeout(draws)
  draws=null
  const w=preview
  if(!w.configure(...settings())) throw Error('Bank verification failed')
  w.play_phrase()
  track=new Int16Array(frames*2)
  let peak=0
  for(let i=0;i<frames;i+=48){
    track.set(new Int16Array(w.memory.buffer,w.process(48),96),2*i)
    peak=Math.max(peak,w.measure(0))
  }
  drawPlot()
  const crc=crc32(track)
  $('summary').textContent=(w.measure(1)+w.measure(2))+' sample hits · '+peak+'/4 slots used'
  $('sources').textContent=['Live oscillators and drums','Flash · 8 hits + Reed · Stock bell','SD · 8 hits + Reed + Halo'][bank]
  $('detail').textContent=[
    'Hear the sustained body and Live’s synthesized kit. Restore the SD bank to hear the breath at each strike.',
    'Flash holds shorter attacks. The Halo answer is synthesized because Halo lives only on SD.',
    'At 2 seconds the crash and three Reed notes take all four slots. The kit bell gives up its last 7 ms.'
  ][bank]
  $('proof').textContent='Current take · 240,000 stereo frames · CRC32 '+crc+' · '+w.measure(3)+' stolen · '+w.measure(4)+' drops · '+w.measure(5)+' keys held at the end.'
  document.querySelector('main').dataset.hash=crc
}
function wav() {
  if(draws) render()
  const h=new DataView(new ArrayBuffer(44))
  const word=(p,s)=>[...s].forEach((ch,i)=>h.setUint8(p+i,ch.charCodeAt(0)))
  word(0,'RIFF'); h.setUint32(4,36+track.byteLength,true);word(8,'WAVEfmt ')
  h.setUint32(16,16,true);h.setUint16(20,1,true);h.setUint16(22,2,true)
  h.setUint32(24,rate,true);h.setUint32(28,rate*4,true);h.setUint16(32,4,true)
  h.setUint16(34,16,true);word(36,'data');h.setUint32(40,track.byteLength,true)
  const a=document.createElement('a')
  a.href=URL.createObjectURL(new Blob([h,track],{type:'audio/wav'}))
  a.download='Reed-Room-'+['synth','flash','sd'][bank]+'.wav'
  a.click()
  setTimeout(()=>URL.revokeObjectURL(a.href),30000)
}
function change() {
  stopTrack()
  send('bank',bank,+$('body').value)
  render()
}
function group(key,select) {
  const buttons=document.querySelectorAll('[data-'+key+']')
  for(const b of buttons) b.onclick=()=>{
    for(const o of buttons) state(o,b===o)
    select(+b.dataset[key])
  }
}
async function init(){
  if(location.protocol==='file:') $('offline').hidden=true
  const raw=atob($('engine').textContent)
  module=await WebAssembly.compile(Uint8Array.from(raw,c=>c.charCodeAt(0)))
  preview=new WebAssembly.Instance(module).exports
  preview._initialize()
  keyboard()
  group('bank',v=>{bank=v;change()})
  group('strip',v=>{strip=v;labels()})
  group('vel',v=>velocity=v)
  $('body').onchange=change
  $('pedal').onclick=()=>pedal(!sustain)
  for(const id of ['tone','send']) $(id).oninput=e=>{
    e.target.nextElementSibling.textContent=e.target.value
    stopTrack()
    send('controls',+$('tone').value,+$('send').value)
    clearTimeout(draws)
    draws=setTimeout(render,120)
  }
  $('play').onclick=()=>{if(draws) render(); play()}
  $('wav').onclick=wav
  $('stop').onclick=stopAll
  window.addEventListener('resize',drawPlot)
  window.addEventListener('blur',stopAll)
  window.addEventListener('pagehide',stopAll)
  render()
  document.querySelector('main').inert=false
}
init().catch(err=>{$('error').hidden=false;$('error').textContent=err.message})
