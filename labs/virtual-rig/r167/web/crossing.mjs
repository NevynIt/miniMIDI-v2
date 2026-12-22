import {soundToggle} from './sound.js'
import {roomId,protocol} from './protocol.mjs'
import {Performance,seats,roles,programs,frames,fingerprint} from './performance.mjs'
import {replay} from './replay.mjs'

const $=id=>document.getElementById(id)
const say=(id,text)=>{if($(id).textContent!==text)$(id).textContent=text}
const notice=text=>say('notice',text)
const apc=$('apc')
const seat=location.search==='?B'?1:0
const [external,keys,panel]=roles[seat]
const token=location.hash.slice(1)||Array.from(crypto.getRandomValues(new Uint8Array(16)),
  b=>b.toString(16).padStart(2,'0')).join('')
if(!location.hash)history.replaceState(null,'','#'+token)
const invite=new URL((seat?'?A':'?B')+'#'+token,location.href)
$('open').href=invite
say('open','Open seat '+seats[1-seat]+' ↗')
$('copy').onclick=async()=>{
  try{await navigator.clipboard.writeText(invite.href);notice('Invite copied. Share it privately.')}
  catch{notice('Copy the link from “Open seat '+seats[1-seat]+'”.')}
}
let player,projects,engine,ws,epoch,index,block,online=false,solo,slot=1
let session,next=0,preview,report,checking=false,lastPulse=0
const queue=new Set()
function cut(){
  for(const src of queue){src.stop();src.disconnect()}
  queue.clear()
  preview=null
  next=0
  say('preview','Preview')
}
const sound=soundToggle({
  warn:notice,
  start(s){session=s;say('monitor','Main L/R · local')},
  stop(){session=null;cut();say('monitor','Local audio off')},
  changed(on){if(!session)say('monitor',on?'Tap to listen':'Local audio off')},
  wake:e=>!!e.target.closest('#work,#preview'),
})
function output(pcm,isPreview=false){
  if(!session?.current()||preview)return
  const ctx=session.context
  if(!isPreview&&next>ctx.currentTime+0.12)return // drop late monitor backlog
  const buf=ctx.createBuffer(2,pcm.length/2,48000)
  for(let c=0;c<2;c++){
    const ch=buf.getChannelData(c)
    for(let i=0;i<ch.length;i++)ch[i]=pcm[2*i+c]/32768
  }
  const src=ctx.createBufferSource()
  src.buffer=buf
  src.connect(session.output)
  queue.add(src)
  if(isPreview){preview=src;say('preview','Stop preview')}
  src.onended=()=>{
    queue.delete(src)
    if(preview===src){preview=null;say('preview','Preview')}
  }
  if(next<ctx.currentTime)next=ctx.currentTime+0.025
  src.start(next)
  next+=buf.duration
}
function download(name,data){
  const a=document.createElement('a')
  a.href=URL.createObjectURL(new Blob([data]))
  a.download=name
  a.click()
  setTimeout(()=>URL.revokeObjectURL(a.href),3000)
}
function button(group,text,action){
  const b=document.createElement('button')
  b.textContent=text
  b.onclick=action
  $(group).append(b)
  return b
}
const slots=[],steps=[]
for(let i=1;i<=16;i++){
  const b=button('slots',i,()=>{slot=i;draw()})
  b.setAttribute('aria-label','Slot '+i)
  slots.push(b)
  $('channel').add(new Option('Ch '+i,i-1))
}
for(let i=0;i<32;i++)steps.push(button('steps',i+1,()=>command(6,i)))
for(const [i,name] of ['Saved sound',...programs].entries())$('program').add(new Option(name,i-1))
const set=(b,k,v)=>{if(b.getAttribute(k)!==String(v))b.setAttribute(k,v)}
let lastLamps
function draw(){
  const {x,tickets}=engine
  const mask=x.state(0),playing=x.state(1),muted=x.state(4)
  const pos=x.positionOf(2,4),at=pos&255,first=pos>>8&255
  say('position','Step '+(at+1)+' · Beat '+((pos>>16&255)+1))
  say('follow',playing?'Steps '+(first+1)+'–'+(first+4)+' · Full view 1–32':'Stopped · Browse beats on Steps')
  say('capacity',x.state(7)+'/3 pages · '+x.state(3)+'/6 voices')
  say('master','Master '+x.state(2))
  say('play',playing?'Stop':'Play')
  say('panic',muted?'Resume':'Panic')
  $('panic').classList.toggle('paused',!!muted)
  $('tape').disabled=$('stopTape').disabled=!x.state(5)
  say('rack','Slot '+slot+(mask&(1<<(slot-1))?' active':' unloaded')+' · '+(x.state(5)?'Take '+x.state(5):'No tape'))
  slots.forEach((b,i)=>{
    set(b,'aria-pressed',i+1===slot)
    b.classList.toggle('loaded',!!(mask&(1<<i)))
    b.title='Slot '+(i+1)+(mask&(1<<i)?' active':' unloaded')
  })
  steps.forEach((b,i)=>{
    set(b,'aria-current',i===at?'step':'false')
    b.classList.toggle('window',i>=first&&i<first+4)
  })
  for(const i of [0,1])$(i?'b':'a').classList.toggle('on',tickets.has(roles[i][0]))
  const lamps=engine.lights(seat)
  if(!lamps)return
  for(let j=0;j<220;j+=4){
    if(lastLamps&&lastLamps[j+1]===lamps[j+1]&&lastLamps[j+3]===lamps[j+3])continue
    apc.receive(apc.ports.feedback,lamps.subarray(j+1,j+4))
  }
  apc.setKeyLights(lamps.subarray(220))
  lastLamps=lamps.slice()
  const layers=apc.keyColours(60).length
  say('keys',layers+(layers===1?' layer':' layers')+' · Keys '+keys+' / Panel '+panel)
}
function applied(op,by,refusal){
  if(refusal)notice(seats[by]+' · '+refusal)
  else if(op[0]==='slot')notice(seats[by]+' · Slot '+op[1]+' · '+(programs[op[2]]??(op[2]===-1?'Activated':'Unloaded')))
  else if(op[0]==='command'&&op[1]<=2)notice(op[1]===1?'Panic · Press Resume to play again':'Ready for new notes')
  else if(op[0]==='detach')notice(seats[op[1]]+' left · Ports released')
  else if(op[0]==='attach')notice(seats[op[1]]+' joined')
  if(engine.x.state(4)){cut();forget()}
  draw()
}
function send(op){
  if(online&&ws?.readyState===1)ws.send(JSON.stringify({type:'action',epoch,op}))
  else if(solo)applied(op,seat,engine.apply(op))
}
const command=(id,value=0)=>send(['command',id,value])
const midi=(role,...bytes)=>send(['midi',role,...bytes])
const tap=n=>{midi(panel,144,n,127);midi(panel,128,n,0)}
for(const [name,n] of [['MIDI',32],['Mixer',34],['Steps',36],['32 steps',27],['Voice',38],['Library',28]]){
  button('pages',name,()=>{tap(98);tap(n)})
}
apc.addEventListener('midioutput',({detail:d})=>midi(d.cable?panel:keys,...d.bytes))
$('up').onclick=()=>midi(panel,176,55,1)
$('down').onclick=()=>midi(panel,176,55,127)
$('play').onclick=()=>command(3,1-engine.x.state(1))
$('panic').onclick=()=>{cut();command(engine.x.state(4)?2:1)}
$('samples').onclick=()=>command(4,(engine.x.state(0)&49152)===49152?0:3)
$('load').onclick=()=>send(['slot',slot,+$('program').value])
$('free').onclick=()=>send(['slot',slot,-2])
$('tape').onclick=()=>command(5,1)
$('stopTape').onclick=()=>command(5,0)
$('system').onclick=()=>midi(external,250,0,0)
say('myPanel','APC '+seats[seat])
say('other',seat?'P85 · split at C4':'MIDI · channels 1–16')
say('tip',seat?'No pedals. Activate slot 2 for C3. G4 plays slot 1.':'Activate slot 10 before playing the kit. Sustain follows the channel where it started.')
for(const id of ['channel','kick','pedal','system'])$(id).hidden=!!seat
for(let n=seat?21:0;n<=(seat?108:127);n++){
  const name=['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'][n%12]
  $('pitch').add(new Option(name+(Math.floor(n/12)-1)+' · '+n,n))
}
$('pitch').value='60'
let sustained
const held=new Map()
function off(b){
  const release=held.get(b)
  if(release){held.delete(b);b.classList.remove('held');midi(external,...release)}
}
for(const [id,pitch] of [['low',48],['high',67],['kick',36],['strike']]){
  const b=$(id)
  function down(){
    if(held.has(b))return
    const ch=id==='kick'?9:+$('channel').value
    const n=pitch??+$('pitch').value
    held.set(b,[128+ch,n,32])
    b.classList.add('held')
    midi(external,144+ch,n,97)
  }
  b.onpointerdown=e=>{b.setPointerCapture(e.pointerId);down()}
  b.onpointerup=b.onlostpointercapture=b.onpointercancel=()=>off(b)
  b.onkeydown=e=>{if([' ','Enter'].includes(e.key)&&!e.repeat)down()}
  b.onkeyup=b.onblur=()=>off(b)
  // Assistive software can activate a button without a pointer or a key pair.
  let keyPress=false
  b.addEventListener('keydown',()=>{keyPress=true})
  b.onclick=e=>{
    if(!e.detail&&!keyPress&&!held.has(b)){down();setTimeout(()=>off(b),140)}
    keyPress=false
  }
}
$('pedal').onclick=()=>{
  const ch=sustained??+$('channel').value
  sustained=sustained===undefined?ch:undefined
  midi(external,176+ch,64,sustained===undefined?0:127)
  set($('pedal'),'aria-pressed',sustained!==undefined)
}
function forget(){
  for(const b of held.keys())b.classList.remove('held')
  held.clear()
  sustained=undefined
  set($('pedal'),'aria-pressed',false)
  lastLamps=null
}
window.addEventListener('blur',()=>{
  for(const b of held.keys())off(b)
  if(sustained!==undefined)$('pedal').click()
})
function stop(){
  clearInterval(solo)
  solo=null
  ws?.close()
  ws=null
  stopLocalInputs()
}
function ready(label){
  say('status',online?'Seat '+seats[seat]+' · Live':'Private rehearsal')
  $('status').classList.toggle('on',online)
  say('project',label)
  say('connection',online?'Leave room':'Rejoin '+seats[seat])
  $('connection').disabled=$('work').inert=$('panic').disabled=$('listen').disabled=$('save').disabled=false
  $('presets').hidden=online&&!!seat
  $('run').disabled=online&&!!seat
  say('run',online?'Cue both players':'Run here')
  draw()
}
function local(data=projects[0],label='Crossing',message='Only this browser is playing.'){
  const candidate=new Performance(player,projects)
  if(data!==projects[0])candidate.open(data)
  candidate.apply(['attach',seat])
  stop()
  engine=candidate
  solo=setInterval(()=>{output(engine.block());draw()},frames/48)
  ready(label)
  notice(message)
}
$('connection').onclick=()=>online?local():join()
function swap(n){
  if(online)send(['project',n])
  else local(projects[n],n?'Overdub':'Crossing')
}
$('reset').onclick=()=>swap(0)
$('after').onclick=()=>swap(1)
$('save').onclick=()=>{
  try{download('Room.mmp',engine.save())}
  catch(e){notice(e.message)}
}
$('private').onclick=()=>$('file').click()
$('file').onchange=async()=>{
  const file=$('file').files[0]
  $('file').value=''
  if(!file)return
  try{
    if(file.size>600000)throw Error('Project exceeds 600,000 bytes.')
    local(new Uint8Array(await file.arrayBuffer()),file.name,'Opened privately · Transport stopped')
  }catch(e){notice('Load refused · '+e.message+' · Current song retained')}
}
const bytes=async name=>{
  const response=await fetch(name)
  if(!response.ok)throw Error('Missing '+name)
  return new Uint8Array(await response.arrayBuffer())
}
let checker
async function check(cue){
  if(checking)return
  checking=true
  for(const id of ['preview','print','edit'])$(id).disabled=true
  const caller=ws
  let ok=false
  say('results','')
  say('checks','Comparing Crossing v1…')
  report=null
  try{
    checker??=await WebAssembly.compile(await bytes('check.wasm'))
    report=await replay(checker,projects[0],seat?127:480)
    ok=true
    say('checks','6 passed · 59 ordered events · 400,000 stereo frames · Print and Hybrid edit match')
  }catch(e){say('checks',e.message)}
  finally{
    checking=false
    for(const id of ['preview','print','edit'])$(id).disabled=!ok
    if(cue&&caller===ws&&ws?.readyState===1)ws.send(JSON.stringify({type:'result',cue,ok}))
  }
}
$('run').onclick=()=>{
  if(online&&ws?.readyState===1)ws.send('{"type":"replay"}')
  else check()
}
$('print').onclick=()=>download('After.mmp',report.after)
$('edit').onclick=()=>download('Return.mmp',report.edit)
$('preview').onclick=async()=>{
  if(preview)return cut()
  if(!sound.enabled)return notice('Enable sound for a local preview.')
  await sound.ready
  if(report&&session){cut();output(new Int16Array(report.pcm.buffer),true)}
}
async function sync(m,socket){
  stopLocalInputs()
  const fresh=new Performance(player,projects)
  if(m.project)fresh.open(projects[m.project])
  let row=0
  // Yield during long rejoins so the heartbeat and UI stay responsive.
  for(let at=0;at<=m.block;at++){
    while(row<m.log.length&&m.log[row][0]===at)fresh.apply(m.log[row++].slice(1))
    if(at<m.block)fresh.block()
    if(at&&at%200===0){
      say('status','Catching up · '+Math.floor(100*at/m.block)+'%')
      await new Promise(resolve=>setTimeout(resolve,0))
      if(socket!==ws)return
    }
  }
  block=m.block
  index=m.log.length
  engine=fresh
  epoch=m.epoch
  online=true
  ready(m.project?'Overdub':'Crossing')
  notice('In sync · '+(seat?'Play G4 or the APC keys.':'Play G4 or invite another player.'))
}
function stopLocalInputs(){
  online=false
  cut()
  forget()
  apc.releaseAll()
}
function receive(m,behind){
  switch(m.type){
    case 'sync':return sync(m,ws)
    case 'tick':{
      const pcm=engine.block()
      if(++block!==m.block||fingerprint(pcm)!==m.hash)throw Error('Digital output diverged at block '+block)
      if(!behind){output(pcm);draw()}
      break
    }
    case 'apply':
      if(m.block!==block||m.index!==++index)throw Error('Missed a room action')
      epoch=m.epoch
      if(engine.apply(m.op)!==m.reason)throw Error('Applied state differs')
      applied(m.op,m.by,m.reason)
      break
    case 'notice':notice(m.reason);break
    case 'offline':local(projects[0],'Crossing',m.reason+' · Playing privately.');break
    case 'replay':check(m.cue);break
    case 'result':say('results',$('results').textContent+' '+seats[m.seat]+(m.ok?' matched':' failed'));break
  }
}
function join(){
  stop()
  $('connection').disabled=$('work').inert=$('panic').disabled=$('save').disabled=true
  say('status','Connecting…')
  if(!roomId.test(token))return local(projects[0],'Crossing','Invalid invitation. Open a new room.')
  try{
    const url=new URL('midi',location.href)
    url.protocol=location.protocol==='https:'?'wss:':'ws:'
    const socket=ws=new WebSocket(url,protocol)
    lastPulse=performance.now()
    socket.onopen=()=>{
      if(socket===ws)socket.send(JSON.stringify({type:'crossing',role:seats[seat],room:token}))
    }
    let tail=Promise.resolve(),pending=0
    socket.onmessage=event=>{
      if(socket!==ws)return
      lastPulse=performance.now()
      pending++
      tail=tail.then(()=>{
        if(socket===ws)return receive(JSON.parse(event.data),--pending>0)
      }).catch(e=>{
        if(socket===ws)local(projects[0],'Crossing',e.message+' · Rejoin to resync.')
      })
    }
    socket.onclose=()=>{
      if(socket===ws)local(projects[0],'Crossing','Disconnected · Rejoin to follow the room.')
    }
  }catch{local(projects[0],'Crossing','Room unavailable · Playing privately.')}
}
setInterval(()=>{
  if(!ws)return
  if(performance.now()-lastPulse>10000)return local(projects[0],'Crossing','Connection timed out · Rejoin to recover.')
  if(ws.readyState===1)ws.send('{"type":"alive"}')
},2500)
window.addEventListener('pagehide',stop)
window.addEventListener('pageshow',e=>{if(e.persisted&&player)join()})
try{
  const [wasm,first,after]=await Promise.all(['player.wasm','Crossing.mmp','After.mmp'].map(bytes))
  player=await WebAssembly.compile(wasm)
  projects=[first,after]
  join()
}catch(e){notice(e.message)}
