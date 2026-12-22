import {Device,encoder,note,pedal,phraseKeys,pitch} from './player.mjs'
import {Client,outputs,nativeLink} from './client.mjs'
import {requestPorts} from '../r116/midi.mjs'
import {soundToggle} from '../web/three/sound.js'

const el=id=>document.getElementById(id)
function text(id,message) {
  const t=String(message)
  if(el(id).textContent!==t) el(id).textContent=t
}
function notice(message,warn=false) {
  text('notice',message)
  el('notice').classList.toggle('warn',warn)
}
const warn=message=>notice(message,true)
const client=new Client(message=>{
  el('confirmed').checked=false
  warn(message)
})
const keys=new Map(),history=new Float32Array(128)
let local,alpha,draft,access,opening=false,serial=0,audio,next=0
let before=performance.now(),lastDraw=0,lastLog
const online=location.protocol!=='file:'
el('ports').hidden=online
el('offline').hidden=!online
el('save').hidden=!online
el('home').hidden=!online
if(!online) el('operator').open=true
for(const button of document.querySelectorAll('button')) button.disabled=true

const sound=soundToggle({
  hide:true,canStart:()=>!!client.link?.device,
  wake:event=>!!event.target.closest('#phrase,#chord,#notes,#band') ||
    (event.type==='keydown' && /^[asdf]$/i.test(event.key) && !event.target.closest('input,select')),
  start(session){audio=session;next=0;session.output.gain.value=.45},
  stop(){audio=null},warn
})
function stream(pcm) {
  if(!audio?.current())return
  const {context,output}=audio
  const buffer=context.createBuffer(2,pcm.length/2,48000)
  for(let ch=0;ch<2;ch++){
    const row=buffer.getChannelData(ch)
    for(let i=0;i<row.length;i++) row[i]=pcm[2*i+ch]/32768
  }
  const source=context.createBufferSource()
  source.buffer=buffer
  source.connect(output)
  if(next<context.currentTime+.004)next=context.currentTime+.035
  source.start(next)
  next+=buffer.duration
}
function release() {
  const interrupted=client.pending.length>0
  keys.clear()
  if(interrupted && client.link?.name==='MIDI'){
    leave()
    warn('Disconnected after a partial phrase. Check the MIDI page before rejoining.')
    return 1
  }
  const missed=client.release()
  if(!missed && interrupted)warn('Phrase cancelled. Check the MIDI page before playing again.')
  return missed
}
function leave() {
  serial++
  sound.mute()
  draft=undefined
  const interrupted=client.pending.length>0
  keys.clear()
  const missed=client.leave()
  if(!missed) {
    if(interrupted)warn('Phrase cancelled. Check the MIDI page before rejoining.')
    else notice('Left the destination. No Stop or clock command was sent.')
  }
  el('confirmed').checked=false
  if(alpha) draw()
  return !missed
}
function choose(device,name) {
  if(client.link?.device===device) return
  if(!leave())return
  client.join({device,name,write:(p,b)=>device.write(p,b)})
  notice(device===alpha?'Joined the simulated Alpha. The band has its own clock.':'Playing locally. Try the kit and Reed phrase.')
  draw()
}
el('local').onclick=()=>choose(local,'Local')
el('sim').onclick=()=>choose(alpha,'Sim')
el('leave').onclick=leave
el('band').onclick=()=>{
  alpha.toggleBand()
  notice(alpha.state().playing?'Paused the simulated band.':'Started the simulated band. Change destinations to compare the sound.')
}
el('restore').onclick=()=>{
  const page=client.link?.device?.state().page
  if(![5,12].includes(page) || client.pending.length)return
  release()
  for(const key of page===5?[98,32]:[32]) {
    client.send(1,note(key,127))
    client.send(1,note(key,0))
  }
  notice('Returning the model to its MIDI page.')
}
el('phrase').onclick=()=>{
  if(client.link?.device && client.link.device.state().page!==0) {
    warn('The model left its MIDI page during a phrase. Restore the page before playing again.')
    return
  }
  if(client.phrase(performance.now())) notice('Four kicks on Drums, then four notes on MIDI.')
  draw()
}
el('chord').onclick=()=>{
  if(client.chord())notice('D4, F4 and A4 released under sustain. Try Leave, then join again.')
  draw()
}
el('release').onclick=()=>{
  const playing=client.pending.length>0
  if(!release() && !playing)notice('Released browser keys and pedal. The transport is unchanged.')
  draw()
}
el('pedal').onclick=()=>{
  client.send(0,pedal(!client.contacts.held.has(256)))
  draw()
}
for(const [id,direction] of [['up',1],['down',-1]]) el(id).onclick=()=>{
  if(client.send(1,encoder(direction))) notice('Sent one relative K8 turn. Check the master at the destination.')
}
el('draft').onclick=()=>{
  draft=client.draft(alpha.state(),1)
  notice('Staged one turn at '+draft.base+'. Move APC +1 before applying to test an outdated value.')
  draw()
}
el('other').onclick=()=>{
  // The R110 player gives the APC priority over the shared Panel lane.
  // Retire that simulated controller only after its event has drained.
  alpha.write(1,encoder(1),true)
  alpha.advance(1)
  alpha.detach(true)
  notice('The simulated APC moved the master and disconnected. Check the old value before writing.')
  draw()
}
el('apply').onclick=()=>{
  if(!client.apply(draft)) warn('Master changed. Discarded the stale turn without sending it. Stage a new turn from the current value.')
  else notice('Sent the staged turn. Check the updated master on the model.')
  draft=undefined
  draw()
}

const controls=[]
for(const [i,n] of phraseKeys.entries()) {
  const button=document.createElement('button')
  button.textContent=pitch(n)
  button.dataset.key='ASDF'[i]
  button.setAttribute('aria-keyshortcuts',button.dataset.key)
  button.setAttribute('aria-label',pitch(n))
  button.disabled=true
  el('notes').append(button)
  controls.push(button)
  const press=id=>{
    if(!button.disabled && !client.pending.length && !keys.has(n) && client.send(0,note(n,92)))keys.set(n,id)
  }
  const lift=id=>{
    if(keys.get(n)!==id)return
    keys.delete(n)
    client.send(0,note(n,0))
  }
  button.onpointerdown=e=>{
    if(e.button!==0)return
    button.setPointerCapture(e.pointerId)
    press(e.pointerId)
  }
  button.onpointerup=button.onpointercancel=button.onlostpointercapture=e=>lift(e.pointerId)
  button.onclick=e=>{
    if(e.detail===0) {press('tap');setTimeout(()=>lift('tap'),160)}
  }
  window.addEventListener('keydown',e=>{
    if(e.repeat || e.altKey || e.ctrlKey || e.metaKey || e.target.closest('input,select'))return
    if(e.key.toUpperCase()===button.dataset.key)press(e.code)
  })
  window.addEventListener('keyup',e=>lift(e.code))
}
window.addEventListener('blur',release)
window.addEventListener('pagehide',leave)
window.addEventListener('beforeunload',leave)
document.addEventListener('visibilitychange',()=>{
  if(document.hidden) leave()
  before=performance.now()
})

function listPorts() {
  for(const name of ['keyPort','panelPort']) {
    const select=el(name)
    select.replaceChildren(new Option('Choose an output',''))
    for(const port of outputs(access))select.add(new Option(port.name,port.id))
    select.onchange=()=>{el('confirmed').checked=false}
  }
  el('confirmed').checked=false
}
el('access').onclick=async()=>{
  if(online || opening)return
  try {
    access=await requestPorts()
    listPorts()
    if(outputs(access).length<2)warn('Two connected R110 MIDI outputs are required. No substitute was selected.')
    else notice('Check the cable labels independently before joining. No notes have been sent.')
  } catch {warn('MIDI unavailable or permission denied. Local play and simulation remain available.')}
}
el('connect').onclick=async()=>{
  if(online || !access || !el('confirmed').checked || opening)return
  const keysOut=access.outputs.get(el('keyPort').value),panelOut=access.outputs.get(el('panelPort').value)
  if(!leave())return
  opening=true
  const attempt=serial
  try {
    const link=await nativeLink(access,keysOut,panelOut,()=>{
      leave()
      warn('Native output lost. Check held keys at Alpha. Rejoin explicitly after recovery.')
    })
    if(serial!==attempt || document.hidden) {link.close();return}
    client.join(link)
    notice('Native MIDI · Send only. Monitor actual gates and PCM separately. No browser lamp return.')
  } catch(e) {warn(e.message)}
  finally {opening=false;draw()}
}
const pulses=Array.from({length:16},()=>{
  const led=document.createElement('i')
  el('pulses').append(led)
  return led
})
function plot(v) {
  const canvas=el('wave'),w=canvas.clientWidth,h=canvas.clientHeight,scale=devicePixelRatio||1
  if(canvas.width!==Math.round(w*scale)||canvas.height!==Math.round(h*scale)) {
    canvas.width=Math.round(w*scale);canvas.height=Math.round(h*scale)
  }
  const ctx=canvas.getContext('2d')
  ctx.setTransform(scale,0,0,scale,0,0)
  ctx.clearRect(0,0,w,h)
  history.copyWithin(0,1)
  history[history.length-1]=v
  const step=w/history.length
  for(let i=0;i<history.length;i++) {
    const height=Math.min(h*.95,Math.max(1,history[i]*h/13000))
    ctx.fillStyle=height===1?'#335065':'#92ceff'
    ctx.fillRect(i*step,(h-height)/2,Math.max(1,step-1),height)
  }
}
function draw() {
  const link=client.link,simulating=link?.device===alpha,native=link?.name==='MIDI'
  const busy=client.pending.length>0, held=client.contacts?.held
  const s=alpha.state()
  el('local').setAttribute('aria-pressed',String(link?.device===local))
  el('sim').setAttribute('aria-pressed',String(simulating))
  el('leave').disabled=!link&&!opening
  el('monitor').hidden=native
  el('sent').hidden=!native
  el('compare').hidden=native
  if(native) {
    text('sentKeys',link.sent[0])
    text('sentPanel',link.sent[1])
    text('sentLast',link.last||'—')
  }
  text('destination',!link?'Detached':native?'Native · send only':simulating?'Alpha · model':'Local')
  for(const id of ['phrase','chord','pedal','down','up'])el(id).disabled=!link||busy
  const selected=link?.device?.state()
  const wrongPage=!busy && !!selected?.page
  el('restore').hidden=!wrongPage
  el('chord').disabled ||= !!held?.size||wrongPage
  el('phrase').disabled ||= !!held?.size||wrongPage
  el('release').disabled=!link
  el('band').disabled=native || (busy && simulating)
  el('pedal').setAttribute('aria-pressed',String(!!held?.has(256)))
  text('contacts',keys.size?keys.size+' down':held?.has(256)?'Pedal down':'No keys down')
  text('level',link?.device?selected.master+' · PCM '+selected.lastPeak:native?'No readback':'Detached')
  controls.forEach((b,i)=>{
    b.disabled=!link||busy||wrongPage
    b.classList.toggle('active',!!held?.has(phraseKeys[i]))
  })
  el('other').disabled=el('draft').disabled=!simulating||busy
  el('apply').disabled=!simulating||!draft||busy
  el('connect').disabled=native||!access||!el('confirmed').checked||opening
  el('access').disabled=native||opening
  text('band',s.playing?'Pause band':'Start band')
  text('bandHelp',native?'Model only. Native state is unavailable here.':s.playing?
    'Follow the clock as the browser leaves and rejoins.':'Start the backing here, then join and hold Dm.')
  const tick=Math.floor(s.position/720000)
  pulses.forEach((b,i)=>b.classList.toggle('current',s.playing && i===tick%16))
  text('clock',s.playing?'Bar '+(1+Math.floor(tick/16))+' · Step '+(1+tick%16):'Stopped')
  text('run','Run '+s.run+' · '+(s.ms/1000).toFixed(1)+' s')
  text('peak','PCM peak '+s.lastPeak)
  text('held',s.held)
  text('master',s.master)
  text('hits',s.attacks)
  text('clips',s.clips)
  text('conflicts',s.conflicts)
  text('route','PC session '+s.session+' · MIDI route '+s.route.toString(16))
  text('sustain',s.pedal?'Down':'Up')
  if(!native)plot(s.lastPeak)
  if(lastLog!==client.log.at(-1)) {
    lastLog=client.log.at(-1)
    text('count',client.log.length+' retained')
    el('packets').replaceChildren(...client.log.slice(-8).reverse().map(([name,port,...bytes])=>{
      const li=document.createElement('li')
      li.textContent=name.padEnd(6)+'  '+port+'   '+bytes.map(b=>b.toString(16).padStart(2,'0')).join(' ')
      return li
    }))
  }
}
function pump() {
  const now=performance.now(),elapsed=Math.floor(now-before)
  if(elapsed<1)return
  before+=elapsed
  const blocks=Math.min(64,elapsed)
  for(const device of [local,alpha])device.advance(blocks,device===client.link?.device && audio?stream:null)
  client.advance(now)
  if(now-lastDraw>45){draw();lastDraw=now}
}
try {
  const pair=await Promise.all([Travel(),Travel()])
  local=new Device(pair[0])
  alpha=new Device(pair[1])
  for(const b of document.querySelectorAll('button'))b.disabled=false
  choose(local,'Local')
  before=performance.now()
  setInterval(pump,10)
} catch(e) {
  console.error(e)
  warn('The offline player failed to start. Open the complete page in a WebAssembly browser.')
}
