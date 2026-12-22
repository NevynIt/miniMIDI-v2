const $=id=>document.getElementById(id)
const voices=['APC','Guest','PC','Clip']
const tracks=[...document.querySelectorAll('.track')]
const choices=[...document.querySelectorAll('[data-take]')]
const pitch=v=>v?['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'][v%12]+(Math.floor(v/12)-1):'—'
const stride=324, frames=48, length=8000
let api, ram, choice=0, running=false, latched=false, index=0, startTime=0, timer=0, nextAudio=0
let bars=[], recordTest=false, lastRow=null
const playing=new Set()
function flush(){
  for(const src of playing){src.stop();src.disconnect()}
  playing.clear()
  nextAudio=0
}
function error(s){$('error').hidden=false;$('error').textContent=String(s)}
const monitor=createMonitor({stop:flush,error})
function sound(ptr,count){
  if(!monitor.enabled||latched||!count)return
  const c=monitor.context(), block=c.createBuffer(2,count*frames,48000)
  const l=block.getChannelData(0),r=block.getChannelData(1)
  for(let k=0;k<count;k++){
    const row=new Int16Array(ram.buffer,ptr+k*stride,96)
    for(let i=0;i<frames;i++){
      l[k*frames+i]=row[i*2]/32768
      r[k*frames+i]=row[i*2+1]/32768
    }
  }
  const src=c.createBufferSource()
  src.buffer=block
  src.connect(monitor.output)
  playing.add(src)
  src.onended=()=>{playing.delete(src);src.disconnect()}
  if(nextAudio<c.currentTime||nextAudio>c.currentTime+.2) nextAudio=c.currentTime+.035
  src.start(nextAudio)
  nextAudio+=count/1000
}

const pads=[]
for(let i=0;i<55;i++){
  const lamp=document.createElement('span')
  lamp.className='lamp'+(i>=53?' extra':i>=48?' side':i>=40?' bottom':'')
  lamp.style.gridRow=String(i<40?1+Math.floor(i/8):i<48?6:i<53?i-47:7)
  lamp.style.gridColumn=i<48?String(i%8+1):i<53?'9':i===53?'1 / span 2':'3 / span 2'
  $('lights').append(lamp)
  pads.push(lamp)
}
const palette={1:'#9293a7',2:'#c2c3d6',3:'#fff',5:'#ff796e',9:'#ffa16b',13:'#fcdd66',
  17:'#c2ef6a',21:'#80e7ac',25:'#75ead4',29:'#69ced8',33:'#6ec6ff',37:'#819cf7',
  41:'#9082ff',45:'#b08aff',49:'#ce94fe',53:'#fc8ec3',56:'#ff90a4'}
function lamps(data){
  pads.forEach((pad,i)=>{
    const v=data?.[i]||0, value=v&255
    if(pad.dataset.value===String(v))return
    pad.dataset.value=String(v)
    pad.style.background=value?(palette[value]||'#e3d6fb'):''
    pad.style.opacity=value?String(.5+Math.min((v>>8)&15,6)/12):'1'
    pad.title='Lamp '+(i+1)+' · '+(v?'0x'+v.toString(16):'unlit')
  })
}
for(let t=0;t<=8;t+=2){
  const node=document.createElement('span')
  if(t<8) node.style.left=t*12.5+'%'
  node.textContent=t+'s'
  $('ticks').append(node)
}
const messages=[
  ['APC leaves. The clip holds D4.', 'The pedal leaves with the keyboard. F4, A4 and the clip’s D4 ring through the break.'],
  ['Guest leaves. Both D4s stay.', 'The guest F4 clears along with its pedal. The two D4s and the PC’s A4 continue.'],
  ['PC leaves. Both D4s stay.', 'Only the A4 leaves. The two D4s and guest F4 survive with the backing band.'],
  ['One release gets lost.', 'The APC queue fills. Its session changes and 32 old packets expire. The clip keeps D4.'],
  ['All four notes disappear.', 'The original reset cuts every held note. The sequencer keeps its clock, so the next drum can still sound.'],
  ['Every voice goes quiet.', 'Shift + Stop clears the notes, the effects and the queued scene. The Record button cannot restart the band.']
]
function plot(){
  const view=rolls[choice]
  $('bars').replaceChildren()
  bars=[]
  for(let i=0;i<4;i++){
    for(const [a,b,n,down] of view.tracks[i]){
      const e=document.createElement('span')
      e.className=down?'note':'note pedal'
      e.style.setProperty('--ink',tracks[i].style.getPropertyValue('--ink'))
      e.style.left=(a/80)+'%'
      e.style.width=((b-a)/80)+'%'
      e.style.top=(i*48+16-Math.max(-8,Math.min(11,(n-66)*.87)))+'px'
      e.title=voices[i]+' · '+pitch(n)+' · '+a+'–'+b+' ms'+(down?'':' · sustain')
      $('bars').append(e);bars.push({a,b,e})
    }
  }
  const wave=$('wave'), c=wave.getContext('2d')
  c.clearRect(0,0,wave.width,wave.height)
  c.fillStyle='#c9cce0'
  view.wave.forEach((peak,i)=>{
    const h=Math.round(Math.min(45,peak/300))
    if(h)c.fillRect(i*3.5,46-h,2.4,2*h)
  })
  $('cue').textContent=['Pull','Pull','Pull','Full','Reset','Panic'][choice]
  $('middle').textContent=messages[choice][0]
  $('survival').textContent=messages[choice][1]
  $('end').textContent=choice===5?'Only Play can restart':choice===4?'The clock keeps going':'Scene B lands on time'
  $('rejoin').textContent=choice===5?'Try Record after Panic. When you want the band back, press Play phrase.':
    choice===4?'Scene B launches at 2 s. The next phrase brings the parts back. Compare Unplug APC to keep the chord intact.':
    'The band changes scene at 2 s. A new note starts at 3 s. The old note-off arrives 125 ms later and cannot cut it.'
}
const source=()=>choice<3?choice:0
function story(s,k){
  if(latched)return recordTest||s?.[16]>=6?'Record refused. Only a fresh Play can restart the band.':'Panic cleared the player and the queued scene. Try Record.'
  if(k<750)return 'APC doubles the clip’s D4. Guest and PC add F4 and A4.'
  if(k<825)return 'Voice moves to Bell. The chord still belongs to Reed.'
  if(k<1000)return 'Scene B is queued while the chord stays on Reed.'
  if(k<1500)return 'Keys up. The three pedals hold the chord.'
  if(k<2000)return messages[choice][0]
  if(k<2750)return 'Scene B arrived on the downbeat at frame 96,000.'
  if(k<3000)return choice<3?'Reconnected. The old notes stay off.':'Waiting for the next deliberate note.'
  if(k<3125)return 'A fresh note starts.'
  if(k<3750&&choice!==4)return 'Old note-off and pedal rejected. The new note is still playing.'
  if(k<7750)return 'APC, guest and PC take turns over the same band.'
  return 'Four bars complete. Choose another take to compare.'
}
function caption(message){
  if($('story').textContent!==message)$('story').textContent=message
}
function transport(){
  $('play').textContent=running&&!latched?'■  Stop':'▶  Play phrase'
  $('panic').disabled=latched
  $('record').hidden=!latched
  document.body.classList.toggle('panic',latched)
}
function update(k,s,light){
  if(s)lastRow=s.slice()
  const view=rolls[choice], who=source()
  $('clock').textContent=(k/1000).toFixed(3)+' s'
  $('bar').textContent='Bar '+Math.min(4,1+Math.floor(k/2000))+' / 4'
  $('badge').textContent=latched?'Panic':running?'Live':k?'End':'Ready'
  $('scene').textContent=latched?'Stopped':s?.[11]?'B queued':s?.[10]?'Scene B':'Scene A'
  $('needle').style.left='calc('+k/80+'% - '+(k===8000?2:0)+'px)'
  for(const {a,b,e} of bars)e.classList.toggle('active',running&&!latched&&a<=k&&k<b)
  for(let i=0;i<4;i++){
    const on=s&&s[i]&&!latched, gone=Boolean(s&&i<3&&!(s[6]&(1<<i)))
    tracks[i].classList.toggle('playing',!!on)
    tracks[i].classList.toggle('gone',gone)
    tracks[i].lastElementChild.textContent=latched?'—':s?(gone?'Out':pitch(s[i])):pitch([62,65,69,62][i])
  }
  $('page').textContent=latched?'Stopped':s&&!(s[6]&1)?'Offline':({6:'Voice',3:'Scenes',2:'Mixer'})[s?.[9]]||'Preview'
  lamps(latched&&!light?null:light||view.lamps)
  $('session').textContent=voices[who]+' '+(s?((s[6]&(1<<who))?s[17+who]:'out'):[17,19,21][who])
  $('stale').textContent=s?.[13]||0
  $('late').textContent=s?.[15]||0
  $('where').textContent=s?'Frame '+(k*48).toLocaleString('en-US'):'48 kHz stereo'
  if(s||latched)caption(story(s,k))
  else caption(['Watch the two D4s at the dashed line. The purple note ends and the green note carries on.',
    'Follow the orange guest note at the dashed line. Both D4s continue.',
    'Follow the blue PC note at the dashed line. Both D4s continue.',
    'The APC stays connected, but one lost release forces a new session.',
    'Compare the old global reset with Unplug APC. Watch all four lanes at the dashed line.',
    'Every lane goes quiet at the dashed line. Then try Record.'][choice])
  transport()
}
function run(){
  const until=Math.min(length,Math.floor(performance.now()-startTime))
  if(until<=index)return
  if(until-index>250&&!latched){
    stop(true);caption('The browser paused. Press Play phrase for a fresh start.')
    return
  }
  let ptr
  while(index<until){
    const count=Math.min(50,until-index),base=api.advance(count)
    if(!base)throw Error('Missing Live block')
    ptr=base+(count-1)*stride
    if((ram[ptr+314]&2)&&!latched){
      latched=true;flush()
    }
    sound(base,count)
    index+=count
  }
  if(index===length){clearInterval(timer);running=false}
  update(index===length?index:index-1,ram.subarray(ptr+302,ptr+322),new Uint16Array(ram.buffer,ptr+192,55))
}
function start(){
  clearInterval(timer);flush()
  if(!api.begin_take(choice))throw Error('Cannot start the APC player')
  index=0;latched=recordTest=false;running=true;lastRow=null
  update(0)
  startTime=performance.now()
  timer=setInterval(run,20)
}
function stop(panic){
  clearInterval(timer);running=false;flush()
  if(!api.panic_now())throw Error('Emergency clear failed')
  latched=panic
  update(panic?index:0,panic?lastRow:null)
  if(!panic)caption('Stopped. Press Play phrase for a fresh take.')
}
function choose(next){
  const replay=running&&!latched
  clearInterval(timer);flush();running=false
  if(replay&&!api.panic_now())throw Error('Could not clear previous phrase')
  choice=next
  choices.forEach((button,j)=>button.setAttribute('aria-pressed',j===next?'true':'false'))
  plot(); update(0,latched?lastRow:null)
  if(replay)start()
}
async function initialize(){
  api=(await WebAssembly.instantiate(Uint8Array.from(atob(binary),c=>c.charCodeAt(0)),{})).instance.exports
  api._initialize()
  ram=new Uint8Array(api.memory.buffer)
  if(!api.begin_take(0))throw Error('The performance did not load.')
  if(location.protocol!=='file:')$('back').hidden=$('offline').hidden=false
  for(const [id,text] of Object.entries(downloads))
    $(id).href=URL.createObjectURL(new Blob([text],{type:'text/csv'}))
  choose(0)
  $('play').disabled=false
  $('play').onclick=()=>running&&!latched?stop(false):start()
  $('panic').onclick=()=>stop(true)
  $('record').onclick=()=>{
    if(!api.try_record())throw Error('Unexpected restart')
    recordTest=true;caption(story())
  }
  choices.forEach((button,i)=>button.onclick=()=>choose(i))
  window.addEventListener('keydown',e=>{if(e.key==='Escape'&&!e.repeat)stop(true)})
  window.addEventListener('pagehide',()=>{if(running)stop(latched);else flush()})
}
initialize().catch(error)
