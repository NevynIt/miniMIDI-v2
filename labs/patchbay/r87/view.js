const $ = id => document.getElementById(id)
const plan = JSON.parse(recipe)
const moduleBytes = Uint8Array.from(atob(binary), c => c.charCodeAt(0))
const model = new WebAssembly.Module(moduleBytes)
const playerNames = ['A','B']
const tones = ['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B']
const note = k => tones[k%12] + (Math.floor(k/12)-1)
const bytes = nums => nums.map(v=>v.toString(16).toUpperCase().padStart(2,'0')).join(' ')
const reasons = ['Play','Unplug','Reconnect','Panic']
const message = (s,a,b) => {
  if ((s>>4)===11 && a===64) return b>=64?'Pedal down':'Pedal up'
  if ((s>>4)===9 && b) return note(a)+' on'
  if ([8,9].includes(s>>4)) return note(a)+' off'
  return 'MIDI'
}

function machine() {
  const api = new WebAssembly.Instance(model).exports
  api._initialize()
  const u = new Uint32Array(api.memory.buffer)
  const pcm = new Int32Array(api.memory.buffer)
  const port = api.inputs()>>>2
  const scope = new Int32Array(384)
  let cursor=0
  function tick(op, val, events) {
    u.set([op,val,32,events.length],port)
    events.forEach((e,i)=>u.set([e[0],0,...e.slice(1)],port+4+5*i))
    const p=api.step()>>>2
    if (!p) throw Error('Rejected operation '+op)
    return p
  }
  function step(op=0, val=0, events=[]) {
    const p=tick(op,val,events)
    const head=u.subarray(p,p+32)
    if (op===1) { scope.fill(0);cursor=0 }
    scope.set(pcm.subarray(p+32,p+64),cursor)
    cursor=(cursor+32)%scope.length
    const h={}
    plan.fields.forEach((field,i)=>h[field]=head[i])
    h.log=[]
    for(let i=0;i<h.messages;++i)
      h.log.push(Array.from(u.subarray(p+96+i*8,p+104+i*8)))
    return h
  }
  const voiceIndex=plan.fields.indexOf('voices')
  function render(out,at,op=0,val=0,events=[]) {
    const p=tick(op,val,events)
    if(out) out.set(pcm.subarray(p+32,p+64),at)
    return u[p+voiceIndex]
  }
  return {step,render,waveform:()=>Array.from(scope,(_,i)=>scope[(cursor+i)%scope.length])}
}

// Keep the evidence clock deterministic. Independent copies of the same
// instrument run at listening speed, including while switching destinations.
const previews={local:machine(),stage:machine(),lost:machine()}
let active=0, nextTime=0
const monitor=createMonitor({
  start() { $('warning').hidden=true; pump() },
  stop:()=>{ nextTime=0 },
  error:text=>{ $('warning').textContent=text; $('warning').hidden=false }
})
function flush() {
  monitor.clear()
  nextTime=0
}
$('target').onchange=flush
// A USB receiver knows only its delivered channel messages. Map that single
// port to one keyboard. Do not forward the physical unplug or local mute.
function received(h) {
  return h.log.filter(row=>row[0]===2).map(row=>[0,row[3],row[4],row[5]])
}
function preview(op=0,val=0,events=[],h,control) {
  const reset=op===1 || op===5 || op===6
  const target=$('target').value
  if(reset || (op===4 && target==='local')) flush()
  // Each input call advances one 32-frame block. Between inputs, render
  // 12 ms at a time and only copy the selected output into the browser.
  const size=h?32:576
  const out=monitor.enabled?new Int16Array(size):null
  const action=reset?op:0
  for(let i=0;i<size;i+=32) {
    active=previews.local.render(target==='local' && out,i,op,val,events)
    active+=previews.stage.render(target==='stage' && out,i,action,256,h?received(h):[])
    if(!$('lost').hidden || reset)
      active+=previews.lost.render(target==='lost' && out,i,action,256,control?received(control):[])
  }
  if(out) {
    nextTime=Math.max(nextTime,monitor.time+.004)
    monitor.play(out,nextTime)
    nextTime+=size/48000
  }
}
function pump() {
  if (!monitor.enabled) {
    if(active) preview()
    return
  }
  while(active && nextTime<monitor.time+.03) preview()
}
setInterval(pump,12)
const live=machine()
let current, history=[], sample=[], lastPacket, running=false, nextStep
const hands = []
const hint = $('hint').innerHTML
const why = [
  'No saved setup. Both keyboards feed Soft Keys and the other USB devices on their original channels.',
  'Saved split. A plays Studio Zero on USB cable 2. B plays Soft Keys. Unplugged routes wait.',
  'Saved external routes. Both keyboards feed Studio Zero on cable 1. Soft Keys receives no notes.',
  'Saved with no routes. Reconnecting a device keeps the board silent.',
  'Saved layer. Both keyboards feed both synths. The local output starts muted.',
  'Invalid setup. The board falls back to factory routes and the built-in instrument.'
]
function makePlayer(i) {
  const wrap=$('player').content.firstElementChild.cloneNode(true)
  $('players').append(wrap)
  const label=playerNames[i]
  wrap.id='keys'+label
  wrap.querySelector('h2 b').textContent=label
  const select=wrap.querySelector('select')
  const plug=wrap.querySelector('.plug')
  const pedal=wrap.querySelector('.pedal')
  select.setAttribute('aria-label','Keys '+label+' MIDI channel')
  pedal.setAttribute('aria-label','Keys '+label+' sustain')
  for(let n=1;n<=16;++n) select.add(new Option('Ch '+n,n))
  const keys=[]
  const hand={wrap,select,keys,plug,pedal,down:new Set(),sustain:false}
  let white=0
  tones.forEach((name,index)=>{
    const key=document.createElement('button')
    const k=60+index
    key.className='key'
    key.setAttribute('aria-label',label+' '+note(k))
    key.title=label+' · '+note(k)
    if (name.length>1) {
      key.classList.add('black')
      key.style.left=(100*white/7)+'%'
    } else {
      white++
      if(index===0) key.textContent='C4'
    }
    key.onclick=()=>press(i,k,!hand.down.has(k))
    keys.push(key)
    wrap.querySelector('.piano').append(key)
  })
  plug.onclick=()=>toggle(i)
  pedal.onclick=()=>{
    hand.sustain=!hand.sustain
    send([i,0xb0+(+select.value-1),64,hand.sustain?127:0])
  }
  hands.push(hand)
}
makePlayer(0)
makePlayer(1)
const lamps=Array.from({length:16},(_,i)=>{
  const span=document.createElement('span')
  span.textContent=i+1
  document.querySelector('.channels').append(span)
  return span
})
const wireColors=['#62e9c2','#ffaf62']
function drawCables() {
  if (!current) return
  const rig=$('rig').getBoundingClientRect()
  const center=el=>{
    const rect=el.querySelector('.jack').getBoundingClientRect()
    return [rect.left+rect.width/2-rig.x,rect.top+rect.height/2-rig.y]
  }
  const vertical=matchMedia('(max-width:720px)').matches
  let svg=''
  const targets=Array.from(document.querySelectorAll('#sinks .unit'))
  const routes=[]
  for(const [i,p] of hands.entries()) {
    const [x,y]=center(p.wrap)
    for(const [j,d] of targets.entries()) {
      const bit=1<<(4*i+3-j)
      if (!(current.wanted&bit)) continue
      const [a,b]=center(d), ink=wireColors[i]
      const path=vertical?
        'M'+x+' '+y+' C'+x+' '+(y+32)+' '+a+' '+(b-32)+' '+a+' '+b:
        'M'+x+' '+y+' C'+(x+(a-x)*.55)+' '+y+' '+(a-(a-x)*.55)+' '+b+' '+a+' '+b
      const active=!!(current.live&bit)
      const lit=active && (p.down.size||p.sustain) && !current.panic
      const line='<path d="'+path+'" stroke="#152320" stroke-width="8"/>'+
        '<path d="'+path+'" stroke="'+ink+'" stroke-width="'+(lit?4:3)+'" opacity="'+
        (active?(lit?1:.8):.42)+'" '+(active?'':'stroke-dasharray="4 7"')+'/>'
      svg+=line
      routes.push('Keys '+playerNames[i]+' → '+(j?'Studio Zero':'Soft Keys')+(active?'':' pending'))
    }
  }
  $('cables').innerHTML='<g fill="none" stroke-linecap="round">'+svg+'</g>'
  $('routeLabel').title=routes.join('\n')
  for(const [i,el] of [...hands.map(h=>h.wrap),...targets].entries()) {
    const mask=[12,192,136,68][i]
    el.querySelector('.jack').classList.toggle('dark',!(current.live&mask))
  }
}

function log(h) {
  for(const [d,s,offset,status,a,b,cable,why] of h.log) {
    const time=h.frame+offset
    const name=message(status,a,b)
    const to=['Keys A','Keys B','Studio Zero · '+(cable+1),'Soft Keys'][d]
    const hex=bytes([status,a,b])
    if (d===2) lastPacket=hex
    history.unshift([time,'Keys '+playerNames[s],to,(status&15)+1,name,hex,reasons[why]])
  }
  history.length=Math.min(24,history.length)
}
function updateLog() {
  const last=history[0]
  $('latest').textContent=last?
    last[1]+' → '+last[2]+'  /  '+last[4]+'  /  Ch '+last[3]:'Waiting for the first note'
  $('lines').innerHTML=history.map(row=>'<tr>'+row.map(v=>'<td>'+v+'</td>').join('')+'</tr>').join('')
}
function showPlug(btn,d,online) {
  btn.dataset.open=!online
  const label=online?'Unplug':'Connect'
  btn.querySelector('span').textContent=label
  btn.setAttribute('aria-label',label+' '+(['Keys A','Keys B','Studio Zero'][d]))
  btn.disabled=running
}
function paint() {
  const h=current
  $('preset').value=h.preset
  $('preset').disabled=running
  $('why').textContent=why[h.preset]
  $('streams').textContent=h.streams
  $('demo').querySelector('span').textContent=running?'End test':'Run cable test'
  $('panic').textContent=h.panic?'Resume':'Panic'
  $('panic').classList.toggle('resuming',!!h.panic)
  $('hint').innerHTML=h.panic?'Panic is latched. Resume waits for a new note.':hint
  const n=Array.from({length:28},(_,i)=>(h.live>>i)&1).reduce((a,b)=>a+b)
  $('routeLabel').textContent=n+' MIDI routes · '+h.pool+' B USB buffers'
  for(const [i,p] of hands.entries()) {
    const online=!!(h.online&(1<<i))
    const blocked=running||!online||!!h.panic
    p.wrap.classList.toggle('offline',!online)
    p.select.disabled=blocked||p.sustain||p.down.size>0
    p.pedal.disabled=blocked
    p.pedal.setAttribute('aria-pressed',p.sustain)
    p.keys.forEach((key,k)=>{
      key.disabled=blocked
      key.setAttribute('aria-pressed',p.down.has(k+60))
    })
    showPlug(p.plug,i,online)
  }
  $('mute').textContent=h.muted?'Unmute local':'Mute local'
  $('mute').setAttribute('aria-pressed',!!h.muted)
  $('mute').disabled=running
  $('voices').textContent=h.voices+' '+(h.voices===1?'voice':'voices')+(h.sustained?' · '+h.sustained+' sustained':'')
  const peak=Math.max(...sample.map(Math.abs))
  $('level').textContent=h.muted?'Muted':peak?'Peak '+peak:'Digital zero'
  const scale=27/Math.max(1,peak)
  $('wave').setAttribute('d',sample.map((v,i)=>(i?'L':'M')+i+' '+(31-v*scale).toFixed(2)).join(''))
  $('scope').setAttribute('aria-label','8 ms of local PCM, auto scale. Peak '+peak)
  const online=!!(h.online&4)
  $('stage').closest('.unit').classList.toggle('offline',!online)
  showPlug($('stage'),2,online)
  $('cable').textContent='USB '+(h.stageCable+1)
  $('count').textContent=(!online?'Offline · ':'')+h.stage+(h.stage===1?' note':' notes')+(h.stagePedals?' · pedal':'')
  $('packet').textContent=lastPacket||'Ch 1–16'
  lamps.forEach((span,i)=>span.classList.toggle('lit',!!(h.stageChannels&(1<<i))))
  drawCables()
  updateLog()
}
function run(op=0,val=0,events=[]) {
  $('comparison').hidden=true
  $('lost').hidden=true
  if ($('target').value==='lost') {
    $('target').value='stage'
    flush()
  }
  current=live.step(op,val,events)
  preview(op,val,events,current)
  log(current)
  // Show the attack after 24 ms or let the final tail finish.
  const steps=current.owners && current.voices<=current.held+current.sustained?36:current.voices?316:12
  for(let i=0;i<steps;++i) current=live.step()
  sample=live.waveform()
  paint()
}
const send = e => run(0,0,[e])
function press(i,k,on) {
  const hand=hands[i]
  if (running||current.panic||!(current.online&(1<<i))||hand.down.has(k)===on) return
  if(on) hand.down.add(k)
  else hand.down.delete(k)
  send([i,(on?144:128)+(+hand.select.value-1),k,on?i?78:101:19])
}
const held=new Set()
function clearPlayer(i) {
  held.delete(i)
  hands[i].down.clear()
  hands[i].sustain=false
}
function toggle(d) {
  const disconnect=current.online&(1<<d)
  if (d<2) clearPlayer(d)
  run(disconnect?3:2,d)
}
function init(preset) {
  clearTimeout(nextStep)
  running=false
  history=[]
  lastPacket=''
  $('target').value=preset===2?'stage':'local'
  hands.forEach((p,i)=>{
    clearPlayer(i)
    p.select.value=i?3:16
  })
  run(1,256+preset)
}
function stop() {
  clearTimeout(nextStep)
  running=false
  clearPlayer(0)
  clearPlayer(1)
  run(current.panic?6:5)
}
$('preset').onchange=e=>init(+e.target.value)
$('reset').onclick=()=>init(+$('preset').value)
$('panic').onclick=stop
$('stage').onclick=()=>toggle(2)
$('mute').onclick=()=>run(4,+!current.muted)
document.addEventListener('keydown',e=>{
  if(e.repeat||e.altKey||e.ctrlKey||e.metaKey) return
  if(e.key==='Escape'&&!current.panic){stop();return}
  const i=['KeyA','KeyL'].indexOf(e.code)
  if(i>=0 && !running && !hands[i].keys[0].disabled && !hands[i].down.has(60)){
    held.add(i)
    press(i,60,true)
  }
})
function lift(i) {
  if(held.delete(i)) press(i,60,false)
}
document.addEventListener('keyup',e=>lift(['KeyA','KeyL'].indexOf(e.code)))
window.addEventListener('blur',()=>[...held].forEach(lift))

// Both receivers run the exact native score. Only the pauses for the reader
// are stretched. The two test inputs differ only by a dropped cleanup packet pair.
function compare() {
  if(running) {init(0);return}
  init(0)
  running=true
  $('comparison').hidden=false
  $('lost').hidden=false
  $('target').value='stage'
  if ($('comparison').getBoundingClientRect().bottom > innerHeight)
    $('comparison').scrollIntoView({block:'end'})
  const raw=machine()
  const planA=plan.cases.rejoin, planB=plan.cases['lost-cleanup']
  const actions=new Map(planA.actions.map(([frame,...v])=>[frame,v]))
  const fault=new Map(planB.actions.map(([frame,...v])=>[frame,v]))
  const stops=[
    [64,'Play C4 on channel 16.'],[320,'Hold the pedal.'],[2816,'Pull USB. The external synth stays powered.'],
    [3072,'Release C4 while the cable is out.'],[3328,'Lift the pedal. Neither message reached Studio Zero.'],
    [5632,'Reconnect. Only the receiver that got note-off and pedal-up clears.'],
    [6656,'Play a new C4 on channel 3.'],[12032,'Release it. The original C4 is still stuck on the left.'],
    [planA.frames-32,'One stuck C4 with lost releases. Zero with cleanup.']
  ]
  let frame=0, index=0
  function advance() {
    const [target,text]=stops[index++]
    let control
    for(;frame<=target;frame+=32) {
      const events=planA.midi.filter(e=>e[0]===frame).map(e=>e.slice(1))
      const [op,v]=actions.get(frame)||[0,0]
      const [original,arg]=fault.get(frame)||[0,0]
      control=raw.step(original,arg,events)
      current=live.step(op,v,events)
      if(op || events.length || current.messages || control.messages)
        preview(op,v,events,current,control)
      log(current)
      for(const [s,status,k,value] of events) {
        const p=hands[s]
        if ((status>>4)===11) p.sustain=value>=64
        else if((status>>4)===9&&value) p.down.add(k)
        else p.down.delete(k)
      }
    }
    sample=live.waveform()
    $('compareTitle').textContent='Cable test · frame '+target.toLocaleString('en-US')
    $('report').textContent=text
    $('loose').textContent=control.stage
    $('fixed').textContent=current.stage
    running=index<stops.length
    paint()
    if(running) nextStep=setTimeout(advance,900)
  }
  advance()
}
$('demo').onclick=compare
$('recipe').href=URL.createObjectURL(new Blob([recipe],{type:'application/json'}))
$('summary').href=URL.createObjectURL(new Blob([evidence],{type:'text/csv'}))
if(location.protocol!=='file:') {
  $('back').hidden=false
  $('offline').hidden=false
}
const total=Object.keys(plan.cases).length
$('scoreCount').textContent=total+' headless scores · native and browser'
$('finding').textContent='16 channels preserved. No self-echoes or duplicate attacks. One stuck C4 when cleanup was dropped.'
new ResizeObserver(drawCables).observe($('rig'))
init(0)
