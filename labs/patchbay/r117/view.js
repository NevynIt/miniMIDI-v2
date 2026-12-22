const $=id=>document.getElementById(id)
const all=q=>[...document.querySelectorAll(q)]
const band=['Alpha','Bravo','Charlie','Delta']
const roles=['Reed','Octave','Echo','Halo']
const job=['Keys + drums','Plucked voice','Stereo return','Bell answer']
const bits=[1,2,4,8]
const who=mask=>band.filter((_,i)=>mask&bits[i]).join(' + ')
const hosted=location.protocol!=='file:'
$('back').hidden=$('offline').hidden=!hosted
for (const [id,text] of Object.entries(downloads))
  $(id).href=URL.createObjectURL(new Blob([text],{type:id==='vectors'?'application/json':'text/csv'}))
$('cards').innerHTML=band.map((n,i)=>
  '<article class="track" data-board="'+bits[i]+'">'+
  '<div class="line board"><span>'+n+'</span><b>'+('ABCD'[i])+'</b></div>'+
  '<h2>'+roles[i]+'</h2><p>'+job[i]+'</p><canvas aria-hidden="true" width="510" height="128"></canvas>'+
  '<div class="bottom line"><span class="meter"></span>'+
  (i?'<button class="layer" data-bit="'+bits[i]+'" aria-label="Toggle '+n+'" aria-pressed="false"></button>':
    '<span class="badge">Fixed</span>')+'</div></article>').join('')
const cards=all('.track'), labels=all('.meter'), votes=all('#votes i')
const surfaces=all('canvas').map(canvas=>canvas.getContext('2d'))
const palette=cards.map(card=>getComputedStyle(card).getPropertyValue('--hue'))
const guide=previews
const histories=guide.map(()=>new Array(51).fill(0))
const levels=[0,0,0,0]
const bars=all('#progress i'), wires=all('.wires path')
const sc=all('[data-parts]'), layers=all('.layer')
const editable=[...sc,...layers,$('room'),$('lr'),$('try')]
const rowSize=1216
let api, ram, current, running=false, latched=false, index=0, started=0, timer=0, nextAudio=0
let special='', label='Ready', owner=0, down=0, heard=1, mode=0
const sources=new Set()
function flush(){
  for(const src of sources){ src.stop(); src.disconnect() }
  sources.clear()
  nextAudio=0
}
function report(text) {
  $('error').hidden=false
  $('error').textContent=text
}
const monitor=createMonitor({stop:flush,error:report})
function audio(ptr,count) {
  if(!monitor.enabled || !count) return
  const context=monitor.context(), channel=+$('monitor').value
  const buffer=context.createBuffer(2,count*48,48000)
  const l=buffer.getChannelData(0), r=buffer.getChannelData(1)
  for(let k=0;k<count;k++){
    const a=new Int16Array(ram.buffer,ptr+k*rowSize+64+192*channel,96)
    for(let i=0;i<48;i++){
      l[k*48+i]=a[i*2]/32768
      r[k*48+i]=a[i*2+1]/32768
    }
  }
  const src=context.createBufferSource()
  src.buffer=buffer
  src.connect(monitor.output)
  src.onended=()=>{sources.delete(src);src.disconnect()}
  sources.add(src)
  if(nextAudio<context.currentTime || nextAudio>context.currentTime+.20) nextAudio=context.currentTime+.035
  src.start(nextAudio)
  nextAudio+=count/1000
}
$('monitor').onchange=flush
function readback(){
  const p=api.read_state()
  return state(ram.subarray(p,p+56))
}
function measure(ptr,count,preview=false) {
  for(let i=0;i<4;i++){
    let max=0
    for(let j=0;j<count;j++){
      const buf=new Int16Array(ram.buffer,ptr+j*rowSize+64+192*i,96)
      for(let f=0;f<96;f++) max=Math.max(max,Math.abs(buf[f]))
    }
    const hist=preview?guide[i]:histories[i]
    hist.shift(); hist.push(max)
    levels[i]=max
  }
  const tail=ptr+(count-1)*rowSize
  down=ram[tail+56]; owner=ram[tail+57]; heard=ram[tail+58]
}
function draw(i,active) {
  const g=surfaces[i], data=running?histories[i]:guide[i]
  g.clearRect(0,0,510,128)
  g.fillStyle=active?'#142d24':palette[i]
  g.globalAlpha=active?.9:.56
  for(let j=0;j<51;j++) {
    const h=Math.min(62,2+Math.round(data[j]/86))
    g.fillRect(2+j*10,64-h,6,h*2)
  }
  g.globalAlpha=1
}
function describe(s) {
  if(special) return special
  const title='Block '+s.target.toLocaleString('en-US')
  switch(s.result){
    case 'waiting': return 'Waiting for '+who(s.need&~s.got)+' before block '+s.target+'.'
    case 'ready': return 'All required boards agreed. Waiting for block '+s.target+'.'
    case 'applied': return title+' · '+(s.eligible ? 'Reed + '+who(s.eligible) : 'Dry Reed and rhythm')+'. Applied together.'
    case 'missing': return who(s.fault)+' did not reply. Kept revision '+s.revision+'.'
    case 'reboot': return who(s.fault)+' restarted. Rejoin with a fresh change. Reed keeps playing.'
    case 'ram': return 'Too little RAM on '+who(s.fault)+'. Previous mix kept.'
    case 'feedback': return 'Echo would feed itself. Previous mix kept.'
    case 'stale': return 'That edit used an older revision. Previous mix kept.'
    case 'panic': return 'Panic cleared the player. Press Play tour for a fresh start.'
    case 'ok': return running?'Alpha is playing. Add a layer or let the tour continue.':'Play eight bars or choose a mix. Every affected board must agree.'
    default: return 'Change rejected · '+s.result
  }
}
function refresh(force=false) {
  const s=current, p=s.live
  const active=(latched?0:1|s.eligible)
  document.body.classList.toggle('running',running)
  document.body.classList.toggle('latched',latched)
  $('play').disabled=false
  $('play').textContent=running?'■  Stop':'▶  Play tour'
  $('mode').textContent=latched?'Panic':label
  $('revision').textContent='Rev '+s.revision
  $('bar').textContent='Bar '+Math.min(8,1+Math.floor(index/2000))+' / 8'
  for(let i=0;i<8;i++){
    bars[i].style.setProperty('--fill',Math.min(100,Math.max(0,(index-i*2000)/20))+'%')
    bars[i].classList.toggle('current',running && i===Math.floor(index/2000))
  }
  $('keys').classList.toggle('lit',!!(owner&1))
  $('clip').classList.toggle('lit',!!(owner&2))
  $('owner').textContent=!running?'Two players share a pitch.':owner===3?'Two D4s · independent releases':
      owner===1?(down?'Keys hold the chord':'Pedal holds the chord'):'D4 released'
  for(let i=0;i<4;i++) {
    const on=!!(active&bits[i])
    cards[i].classList.toggle('on',on)
    const meter=running&&on?(heard&bits[i]?(levels[i]?(20*Math.log10(levels[i]/32768)).toFixed(1)+' dB':'Rest'):'Waiting'):(on?'Ready':'Off')
    labels[i].textContent=meter
    if(i) {
      layers[i-1].setAttribute('aria-pressed',String(on))
      layers[i-1].textContent=on?'Remove':'+ Add'
    }
    draw(i,on)
    const status=(s.fault&bits[i])?'fail':(s.got&bits[i])?'got':(s.need&bits[i])?'need':''
    votes[i].className=status
    votes[i].title=band[i]+' · '+({fail:'Failed',got:'Agreed',need:'Awaiting reply','':'No vote required'})[status]
  }
  for(const b of sc) b.setAttribute('aria-pressed',String(!latched && +b.dataset.parts===s.eligible))
  for(const el of editable) el.disabled=latched || s.pending
  $('faultTour').disabled=latched
  if(force || $('lr').value!==String(p.lr)) $('lr').value=p.lr
  if(force || $('room').value!==String(p.room)) $('room').value=p.room
  wires.forEach((v,i)=>v.classList.toggle('lit',!!(p.lr&(1<<i))))
  const text=describe(s)
  if($('message').textContent!==text) $('message').textContent=text
  $('message').parentElement.classList.toggle('warn',!['ok','waiting','ready','applied'].includes(s.result))
  $('detail').textContent='Block '+Math.max(0,index-1)+'  ·  Last applied '+s.appliedAt+'  ·  Reply '+s.got+' / required mask '+s.need+
    '  ·  Boots A–D '+s.boot.join(' / ')+'  ·  '+s.result
}
function stop(panic=false,done=false) {
  clearInterval(timer)
  running=false
  latched=panic
  if(!done) {
    flush()
    api.panic_now()
    current=readback()
  }
  owner=down=0
  label=done?'Finished':'Stopped'
  special=panic?'':done?'Eight bars complete. Play again or choose a mix.':'Stopped. Choose a mix to start a new take.'
  if(!panic && !done) {api.start_take(3);current=readback();index=0}
  refresh(true)
}
function tick() {
  const target=Math.min(16000,Math.floor(performance.now()-started))
  if(target<=index) return
  if(target-index>180) {stop();special='Playback paused while the page was busy. Press Play tour to restart.';refresh();return}
  while(index<target) {
    const n=Math.min(50,target-index),ptr=api.advance(n)
    measure(ptr,n);audio(ptr,n)
    index+=n
  }
  current=readback()
  if(index===16000) stop(false,true)
  else refresh()
}
function start(choice) {
  clearInterval(timer)
  flush()
  if(!api.start_take(choice)) throw Error('Could not decode the NIGHT 8 bank')
  running=true;latched=false;owner=0;index=0;special='';mode=choice
  for(const wave of histories) wave.fill(0)
  levels.fill(0)
  label=mode===1?'Tour':mode===2?'Fault take':'Live edit'
  current=readback()
  started=performance.now()
  refresh(true)
  timer=setInterval(tick,25)
}
function change(fields,fault=0) {
  if(latched || current.pending) return
  if(!running || index>15000) start(3)
  label='Live edit';mode=3;special=''
  const s=readback()
  const at=Math.ceil((index+400)/500)*500
  const effective={...s.live,parts:s.eligible}
  const updates=typeof fields==='function'?fields(effective):fields
  const request=cue(s,s.request+1,at,updates)
  ram.set(request,api.request_ptr())
  const code=names[api.issue(fault)]
  if(!['waiting','ram','feedback','stale'].includes(code)) special='Edit · '+code
  current=readback()
  refresh(true)
}
async function initialize() {
  const inst=await WebAssembly.instantiate(Uint8Array.from(atob(binary),c=>c.charCodeAt(0)),{})
  api=inst.instance.exports;api._initialize();ram=new Uint8Array(api.memory.buffer)
  if(!api.start_take(3)) throw Error('The performance did not load.')
  current=readback()
  $('play').onclick=()=>running?stop():start(1)
  $('panic').onclick=()=>stop(true)
  $('faultTour').onclick=()=>start(2)
  $('try').onclick=()=>change(p=>({parts:14,lr:p.lr===6?9:6,room:p.room?0:1}),+$('fault').value)
  $('room').onchange=()=>{ const room=+$('room').value; change(p=>({parts:p.parts|4,room})) }
  $('lr').onchange=()=>{
    const lr=+$('lr').value
    $('monitor').value='5';flush()
    change({lr})
  }
  for(const b of sc) b.onclick=()=>change({parts:+b.dataset.parts})
  for(const b of layers) b.onclick=()=>change(p=>({parts:p.parts^(+b.dataset.bit)}))
  document.addEventListener('keydown',e=>{if(e.key==='Escape') stop(true)})
  window.addEventListener('pagehide',()=>stop())
  refresh(true)
}
initialize().catch(e=>report(e.message))
