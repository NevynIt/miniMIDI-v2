import {cases,run,slots,frames,rate,length,taps,paths,keys,pitches,writers,wave,ownership} from './trace.mjs'
const $=id=>document.getElementById(id)
const source='<!doctype html>\n'+document.documentElement.outerHTML
const palette=['#78f3cd','#87c7ff','#ffca80','#c2a8ff']
const explanations={
  reference:'B hands channel 0 to C while D4 and A4 are held. Jump back to slot 1610 in the event log to see a stale grant rejected before C returns.',
  frame:'Erase frame 70317 across all channels. The echo changes again 96 frames later and once more after its 250 ms delay. The clock stays aligned.',
  grant:'Erase the renewal at slot 1620. Grant 2 expires at slot 1632. The lane goes quiet, but B still holds D5. This run needs a fresh grant to recover.',
  midi:'Erase the frame carrying the C5 release. B rejects the batch and skips both renders for slot 1493. The next C5 attack finally restores matching note state.',
  missing:'Remove the C5 release before encoding. The batch passes every check and all samples match. Compare the held notes from slot 1490 until C5 plays again at 3412.',
  pair:'Both computers play C4 on channel 1. PC 1 moves from USB to TDM, then releases with velocity zero. PC 2 keeps its C4 for 30 more slots.',
  stale:'Both computers hold C4. PC 1 moves to TDM. Watch the late USB attack and release get rejected, then a repeated attack on TDM. The audio matches the clean handover.',
  pedal:'PC 1 holds the pedal through a release, then disconnects. Its note and pedal clear together. PC 2 keeps playing. Reconnecting brings no old notes back.',
  stuck:'PC 2 loses its release at slot 2240. C4 keeps sounding even after the next note ends. Choose Panic here, move forward and select Resume here to allow fresh notes.',
  panic:'Panic cuts the stuck C4 and all pending audio at slot 2260. Resume at 2400 rejects a delayed attack from the old route. The next fresh D4 plays at 2475.'
}
const names=['C','C♯','D','E♭','E','F','F♯','G','A♭','A','B♭','B']
const note=n=>names[n%12]+(Math.floor(n/12)-1)
const display=notes=>notes.map(note).join(' ')||'Clear'
const find=id=>cases.find(c=>c.id===id)
const pcCase=c=>c.trial>=4 && c.trial<=7
const fmt=n=>n.toLocaleString('en-US')
const focusFrame=c=>c.slot*frames+(c.offset||0)
let preview, engine, scenario, trace, against, marks=[], cursor=0, left=0, animation=0, manual=false
let peak
const span=()=>Number($('zoom').value)
const canvas=$('waveform')
const ctx=canvas.getContext('2d')
const backing=document.createElement('canvas')

function drawBackground() {
  const scale=devicePixelRatio, w=canvas.clientWidth,h=canvas.clientHeight
  const chart=backing.getContext('2d')
  canvas.width=backing.width=Math.round(w*scale)
  canvas.height=backing.height=Math.round(h*scale)
  chart.scale(scale,scale)
  const row=(h-45)/4, width=span()
  chart.fillStyle='#101419'
  chart.fillRect(0,0,w,h)
  chart.font='11px Plex,monospace'
  const steps=w<440?2:4
  for(let i=0;i<=steps;i++){
    const x=Math.floor(i*w/steps)
    chart.fillStyle='#27313c'
    chart.fillRect(x,18,1,h-38)
    const f=left+Math.round(i*(width-1)/steps)
    chart.textAlign=i===steps?'right':i===0?'left':'center'
    chart.fillStyle='#9eabb9'
    chart.fillText(width<1000?'#'+f:(f/rate).toFixed(3)+'s',x,h-6)
  }
  for(let k=0;k<4;++k) {
    const y=22+row*(k+.5)
    chart.fillStyle='#2e3945'
    chart.fillRect(0,Math.floor(y),w,1)
    for(const t of [against,trace]) {
      const current=t===trace
      chart.strokeStyle=current?palette[k]:'#6c7889'
      chart.lineWidth=current?1.15:1.75
      chart.beginPath()
      for(let x=0;x<w;++x){
        const a=left+Math.floor(x*width/w), b=left+Math.floor((x+1)*width/w)
        let low=t.pcm[a*4+k],high=low
        for(let f=a+1;f<b;++f) {
          const v=t.pcm[f*4+k]
          if(v<low) low=v
          if(v>high) high=v
        }
        const amp=(row/2-4)/peak[k]
        const top=y-amp*high, bottom=y-amp*low
        if(!x) chart.moveTo(x,top)
        else chart.lineTo(x,top)
        if(high!==low) chart.lineTo(x,bottom)
      }
      chart.stroke()
    }
  }
  // Writer of channel 0 on the common sample clock. A gap stays dark.
  for(let x=0;x<w;++x) {
    const k=Math.floor((left+Math.floor(x*width/w))/frames)
    const r=trace.row(k)
    chart.fillStyle=r.epoch?['#367764','#3b6389','#8c6330'][r.writers&3]:'#383b41'
    chart.fillRect(x,6,1,7)
  }
  for(const entry of marks){
    const x=Math.floor((entry.f-left)*w/width)
    if(x>=0&&x<w){
      chart.fillStyle=entry.warn?'#ff9e92':'#cbd7e3'
      chart.fillRect(x,4,1,11)
    }
  }
}
function drawCursor() {
  const w=canvas.clientWidth,h=canvas.clientHeight
  ctx.drawImage(backing,0,0)
  const x=(cursor-left)*(w-1)/(span()-1)
  ctx.save()
  ctx.scale(devicePixelRatio,devicePixelRatio)
  ctx.fillStyle='#f9fbff'
  ctx.fillRect(Math.floor(x),4,1,h-24)
  ctx.beginPath(); ctx.moveTo(x-5,0); ctx.lineTo(x+5,0); ctx.lineTo(x,6); ctx.fill()
  ctx.restore()
}
function locationAt(f,center=false) {
  cursor=Math.min(length-1,Math.max(0,Math.round(f)))
  if(center||cursor<left||cursor>=left+span()) {
    left=Math.max(0,Math.min(length-span(),cursor-Math.floor(span()/2)))
    drawBackground()
  }
  const k=Math.floor(cursor/frames), r=trace.row(k), base=against.row(k)
  $('frame').value=cursor
  $('scrub').value=cursor
  $('time').textContent=(cursor/rate).toFixed(5)+' s'
  $('slot').textContent='Slot '+k+' / '+(slots-1)+'  ·  +'+(cursor%32)
  $('resume').disabled=!(r.paused && k>scenario.panic)
  $('panic').disabled=!!r.paused
  for(let i=0;i<4;i++) $('sample'+i).textContent=trace.pcm[4*cursor+i]
  const writer=writers(r,true)
  $('lane').innerHTML=[...writer].map((s,i)=>'<div>'+i+'<b class="'+s+'">'+(s==='-'?'—':s)+'</b></div>').join('')
  $('grant').textContent=r.epoch?'Grant '+r.epoch+' · '+writer[0]+' manages the lane'+
    (r.present===3?' · C absent':''):'No active grant · lane silent'
  const fault=r.flagsA|r.flagsB|r.flagsC
  const flags=[[0x100,'Stale grant'],[0x200,'Bad grant'],[0x400,'Pilot loss'],[0x800,'Wrong writer'],
    [0x1000,'MIDI error'],[0x2000,'Expired'],[0x80,'Grant accepted']]
  const signs=flags.filter(([bit])=>fault&bit).map(([,name])=>name)
  $('checks').textContent=signs.join(' · ')||'Lane checks pass'
  $('checks').className=(fault&0xff00)?'warn':''
  $('keys').textContent=display(keys(r))
  $('keys').className=r.held?'':'quiet'
  $('other').textContent=r.low!==base.low||r.high!==base.high?'Compare '+display(keys(base)):'Afterglow · '+r.other+' held'
  for(let pc=1;pc<=2;++pc){
    const p=pitches(r['notes'+pc]), bit=pc===1?1:2
    const path=pcCase(scenario)?paths[r['path'+pc]]:'—'
    const label=!pcCase(scenario)?'No PC input':(r.pedal&bit)?(r.down&bit?'Pedal down':'Sustained'):
      (r.down&bit)?'Key down':'No key down'
    $('pc'+pc).innerHTML='<small>PC '+pc+' · '+path+'</small><strong class="'+(p.length?'':'quiet')+'">'+
      (pcCase(scenario)?display(p):'—')+'</strong><small>'+label+'</small>'
  }
  const blocked=r.stale+r.duplicate
  $('counts').textContent=pcCase(scenario)?r.attacks+' attacks · '+r.releases+' releases · '+blocked+' blocked':
    (r.first+r.second)+' MIDI events applied'
  const active=marks.filter(e=>Math.floor(e.f/frames)===k)
  const warning=active.find(e=>e.warn)
  $('state').textContent=r.paused?'Panic latched':!r.epoch?'Grant expired':warning?.result||
    (r.low!==base.low||r.high!==base.high?'Held notes differ':r.gates===3?'Two owners':r.gates===2?'PC 2 holds':'Running')
  $('state').className=r.paused?'paused':warning||!r.epoch?'warn':''
  for(const e of marks) {
    if(active.includes(e)) e.button.setAttribute('aria-current','true')
    else e.button.removeAttribute('aria-current')
  }
  drawCursor()
}

function logEvents() {
  marks=[]
  const add=(slot,text,result,warn=false,offset=0)=>marks.push({f:slot*frames+offset,text,result,warn})
  let last=0
  for(let k=0;k<slots;++k) {
    const r=trace.row(k)
    if(r.flagsA&256) add(k,'Old grant '+r.offer,'Rejected',true)
    if(r.flagsA&128) add(k,'Grant '+r.offer+' for slot '+r.effective,'Accepted')
    if(r.loss<frames) add(k,'Frame '+(k*frames+r.loss)+' erased','Frame lost',true,r.loss)
    if(last!==r.epoch) {
      add(k,r.epoch?'Grant '+r.epoch+' starts':'End of grant '+last,r.epoch?writers(r)[0]+' manages':'Expired',!r.epoch)
      last=r.epoch
    }
    if(k===1400) add(k,'C withdraws','232 slots')
    if(k===1632&&r.present===7) add(k,'C returns','Present')
    if(r.flagsB&0x1000) add(k,'B rejects the batch','MIDI error',true)
  }
  if(scenario.id==='frame' && !manual) {
    add(2200,'Dry loss reaches C','Echo changes',true,13)
    add(2575,'Delayed repeat','Echo changes',true,13)
  }
  if(scenario.id==='missing' && !trace.row(1490).paused) add(1490,'C5 release omitted before encoding','Missing release',true)
  if(['midi','missing'].includes(scenario.id) && trace.row(3412).low&(1<<24)) add(3412,'C5 plays again','Retrigger')
  for(const e of trace.events) {
    let text=e.action==='panic'?'Panic':e.action==='resume'?'Resume':'PC '+e.pc+' · '+e.path
    if(e.action==='input') text+=' · '+note(parseInt(e.midi.slice(2,4),16))+' · '+e.midi.match(/../g).join(' ')
    if(e.action==='input'&&e.midi.startsWith('B0')) text='PC '+e.pc+' · Sustain pedal'
    if(['move','attach','detach'].includes(e.action)) text+=' · '+e.action
    add(e.slot,text,e.result,['stale','duplicate','dropped','muted','orphan'].includes(e.result))
  }
  marks.sort((a,b)=>a.f-b.f)
  $('events').replaceChildren()
  for (const e of marks) {
    const b=e.button=document.createElement('button')
    b.className='event'+(e.warn?' warn':'')
    b.innerHTML='<span>'+Math.floor(e.f/frames)+(e.f%32?'+'+e.f%32:'')+'</span>'+e.text+'<span>'+e.result+'</span>'
    b.onclick=()=>{stop();locationAt(e.f,true)}
    $('events').append(b)
  }
}
function update() {
  preview?.stop()
  trace=run(engine,scenario)
  const id=manual?scenario.id:({stale:'pair',pedal:'pair',panic:'stuck'}[scenario.id]||'reference')
  const baseline=find(id)
  against=!manual&&id===scenario.id?trace:run(engine,baseline)
  peak=[1,1,1,1]
  let different=0
  for(let i=0;i<trace.pcm.length;++i) {
    const v=trace.pcm[i], ref=against.pcm[i]
    if(v!==ref) ++different
    peak[i%4]=Math.max(peak[i%4],Math.abs(v),Math.abs(ref))
  }
  const comparison=against===trace?'R37 · 7 changes · 1 stale grant · 232 slots without C':
    fmt(different)+' changed samples vs '+baseline.name
  $('differences').textContent=comparison
  $('override').hidden=!manual
  $('override').textContent='Custom Panic at slot '+scenario.panic+(scenario.resume<slots?' · Resume at '+scenario.resume:
    ' · Move to a later slot to resume.')+' Reset restores the preset.'
  logEvents()
  locationAt(cursor,true)
}
function selectCase(id) {
  stop()
  scenario={...find(id)}
  manual=false
  $('select').value=id
  for(const b of $('choices').querySelectorAll('button')) b.setAttribute('aria-pressed',String(b.dataset.id===id))
  $('scenario').textContent=scenario.name
  $('detail').textContent=explanations[id]
  $('focus').textContent=id==='reference'?'Jump to handover':id==='pair'?'Jump to release':'Jump to event'
  $('zoom').value=String(['frame','midi'].includes(id)?96:['reference','grant','missing'].includes(id)?length:9600)
  $('tap').value=pcCase(scenario)?'3':'0'
  cursor=focusFrame(scenario)
  update()
}
function stop(){
  if(animation) cancelAnimationFrame(animation)
  animation=0
  $('play').textContent='▶ Run'
  $('play').setAttribute('aria-label','Run cursor')
}
function download(name,data,type) {
  const a=document.createElement('a')
  a.href=URL.createObjectURL(new Blob([data],{type}))
  a.download=name
  a.click()
  setTimeout(()=>URL.revokeObjectURL(a.href),1000)
}
function install() {
  if(location.protocol==='file:') $('home').hidden=true
  cases.forEach((c,i)=>{
    if(i===0||i===5) $('choices').insertAdjacentHTML('beforeend','<small>'+(i?'Two computers':'Bus and synth')+'</small>')
    const b=document.createElement('button')
    b.dataset.id=c.id
    b.innerHTML='<span>'+String(i+1).padStart(2,'0')+'</span>'+c.name
    b.onclick=()=>selectCase(c.id)
    $('choices').append(b)
    $('select').add(new Option(c.name,c.id))
  })
  taps.forEach((name,i)=>{
    $('tap').add(new Option(name,i))
    $('tracks').insertAdjacentHTML('beforeend','<div style="color:'+palette[i]+'">'+name+'<span id="sample'+i+'"></span></div>')
  })
  $('select').onchange=()=>selectCase($('select').value)
  $('reset').onclick=()=>{preview.mute();selectCase(scenario.id)}
  $('zoom').onchange=()=>{stop();locationAt(cursor,true)}
  $('focus').onclick=()=>{stop();locationAt(focusFrame(scenario),true)}
  $('scrub').oninput=e=>{stop();locationAt(+e.target.value)}
  $('frame').onchange=e=>{stop();locationAt(+e.target.value,true)}
  $('frame').onkeydown=e=>{if(e.key==='Enter') e.target.blur()}
  canvas.onclick=e=>{stop();locationAt(left+e.offsetX*(span()-1)/(canvas.clientWidth-1))}
  $('panic').onclick=()=>{
    preview.mute()
    stop()
    manual=true
    cursor-=cursor%frames
    scenario.panic=cursor/frames
    scenario.resume=slots
    update()
  }
  $('resume').onclick=()=>{
    stop()
    manual=true
    cursor-=cursor%frames
    scenario.resume=cursor/frames
    update()
  }
  $('play').onclick=()=>{
    if(animation) return stop()
    const begin=performance.now(), end=left+span()-1, from=cursor>=end?left:cursor
    $('play').textContent='Ⅱ Pause'
    $('play').setAttribute('aria-label','Pause cursor')
    function tick(now) {
      locationAt(Math.min(end,from+Math.max(0,now-begin)*Math.min(48,span()/2000)))
      if(cursor>=end) stop()
      else animation=requestAnimationFrame(tick)
    }
    animation=requestAnimationFrame(tick)
  }
  const file=()=> 'r48-'+scenario.id+(manual?'-panic-'+scenario.panic+'-'+scenario.resume:'')
  $('audio').onclick=()=>download(file()+'-'+taps[+$('tap').value].replace(' ','-')+'.wav',wave(trace.pcm,+$('tap').value),'audio/wav')
  $('owners').onclick=()=>download(file()+'.csv',ownership(trace),'text/csv')
  $('save').onclick=()=>download('miniMIDI-R48.html',source,'text/html')
  $('loading').hidden=true
  $('desk').hidden=false
  selectCase('stale')
  preview=pcmPreview(()=>({samples:trace.pcm,stride:4,channel:+$('tap').value,name:taps[+$('tap').value]}))
  $('tap').onchange=preview.stop
  new ResizeObserver(()=>locationAt(cursor,true)).observe(canvas)
  document.fonts.ready.then(()=>locationAt(cursor,true))
}
try {
  const bytes=Uint8Array.from(atob(binary),c=>c.charCodeAt(0))
  engine=(await WebAssembly.instantiate(bytes)).instance.exports
  engine._initialize()
  install()
} catch(error) {
  $('loading').hidden=false
  $('loading').textContent='Could not start the offline rehearsal. '+error.message
  throw error
}
