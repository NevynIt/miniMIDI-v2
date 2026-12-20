// Two independent instances of the same WASM build. The timeline is read-only
// relative to the live pads. Space the events out for the ear.
const $ = id => document.getElementById(id)
const spec = JSON.parse(recipe)
const {hz, framesPerSlot: frames, slots} = spec
const links = ['Offline', 'USB', 'TDM']
const edits = ['none','move','detach','attach','panic','resume','back','reject','boost','clean']
const inputs = ['send','arrive','drop','queue']
const results = 'none attack release sustained pedal stale duplicate orphan muted full invalid changed dropped silenced resumed queued'.split(' ')
const module = new WebAssembly.Module(Uint8Array.from(atob(binary), c => c.charCodeAt(0)))
const pressed = (id, value) => $(id).setAttribute('aria-pressed', !!value)
const icon = name => '<svg class="icon"><use href="#i-' + name + '"/></svg>'
const message = text => $('message').textContent = text
const bitCount = num => num.toString(2).split('1').length - 1
const owners = ['—', 'PC 1', 'PC 2', 'Both']
const pitches = ['C4','C♯','D4','D♯','E4','F4','F♯','G4']
const note = midi => pitches[parseInt(midi.slice(2,4), 16) - 60]
function rig() {
  const api = new WebAssembly.Instance(module).exports
  api._initialize()
  const data = new Uint32Array(api.memory.buffer, api.inputs(), 91)
  return function step(slot, events, factor = 1) {
    data.fill(0)
    data[0] = slot
    for (const e of events || []) {
      if (!e.midi) data[1] = edits.indexOf(e.op)
      else data.set([inputs.indexOf(e.op), e.pc, links.indexOf(e.path), e.gen,
        e.serial, parseInt(e.midi,16), (e.due || 0) * factor], 3 + 7 * data[2]++)
    }
    const addr = api.step()
    if (!addr) throw Error('Rejected slot ' + slot)
    return new Int32Array(api.memory.buffer, addr, 196)
  }
}

function logPacket(e, state, i) {
  const result = results[state[20+i*2]]
  const event = e.midi.startsWith('B0') ? (e.midi.endsWith('00')?'Pedal up':'Pedal down') :
    note(e.midi) + (e.midi[0] === '8' || e.midi.endsWith('00') ? ' off' : ' on')
  return {pc:'PC ' + e.pc, event, result, path:e.path, gates:state[21+i*2], midi:e.midi}
}
function logEdit(e, state) {
  const global = ['panic','resume'].includes(e.op)
  const result = {panic:'silenced',resume:'resumed',reject:'rejected'}[e.op] || 'changed'
  return {pc:global ? 'All' : 'PC 1', path:global ? '—' : links[state[1]],
    gates:state[4], event: {move:'Group → TDM',back:'Group → USB',detach:'Detach',
      attach:'Reconnect',reject:'Invalid fader',panic:'Panic',resume:'Resume'}[e.op], result}
}
function describe(rows) {
  if (rows.length === 2) return 'Both players strike C4 on the same frame.'
  const e = rows[0]
  return ({
    'Group → TDM':'PC 1 moves to TDM. Drive doubles, fader halves. Both C4s hold.',
    'Group → USB':'Back to USB. Both C4s keep their phase.',
    'Invalid fader':'Invalid mixer edit rejected. The whole group stays on TDM.',
    Detach:'PC 1 disconnects. Only its sustained C4 clears.',
    Reconnect:'PC 1 returns with a new generation. No replay.',
    Panic:'Panic clears every voice and mutes the output.',
    Resume:'Ready for new notes. Nothing restarts.'
  })[e.event] || ({
    stale:e.path + ' ' + e.event + ' ignored. Old route generation.',
    duplicate:tape.name==='overtaken'?'The release arrives after serial 4. PC 2 stays stuck.':
      e.event + ' ignored. Serial already used.',
    queued:e.pc + ' release held in transit for 13 slots.',
    dropped:'Lost release. PC 2 keeps its C4.',
    sustained:'PC 1 lifts the key. Its own pedal holds C4.',
    pedal:e.pc==='PC 2'?'Pedal up arrives before the earlier release.':'PC 1 presses sustain.',
    muted:e.event + ' ignored during Panic.',
    orphan:'Release without a matching key. No change.'
  })[e.result] || e.pc + ' · ' + e.event + ' · ' + (e.gates ? owners[e.gates] + ' still playing' : 'Both clear')
}

// Render the exact 240,000 samples first. Dilation adds extra engine calls
// between original events, so the oscillator still runs at concert pitch.
function render(name) {
  const events = spec.cases[name], bySlot = new Map(), due = new Map()
  for (const e of events) {
    if (!bySlot.has(e.slot)) bySlot.set(e.slot, [])
    bySlot.get(e.slot).push(e)
    if (e.due) due.set(e.due, e)
  }
  const first = events[0].slot-5, last = events.at(-1).slot+12
  const factor = last-first > 200 ? 20 : 75
  const ticker = rig(), keys = new Int16Array(slots*frames)
  const states = [], log = new Map()
  for (let k=0; k<slots; k++) {
    const rows = bySlot.get(k)
    const s = ticker(k,rows)
    keys.set(s.subarray(164,196), k*frames)
    if (k >= first && k <= last) states[k] = s.slice(0,20)
    if (rows || due.has(k)) {
      let i=0
      const seen = due.has(k) ? [logPacket(due.get(k),s,i++)] : []
      for (const e of rows || []) seen.push(e.midi ? logPacket(e,s,i++) : logEdit(e,s))
      if (i !== s[16]) throw Error('Missing outcome at slot ' + k)
      log.set(k,seen)
    }
  }
  const slow = rig(), demo = new Int16Array((last-first+1)*factor*frames)
  for (let i=0; i<demo.length/frames; i++) {
    const k=first*factor+i
    const s=slow(k, i%factor === 0 ? bySlot.get(k/factor) : undefined, factor)
    demo.set(s.subarray(164,196),i*frames)
  }
  return {name,first,last,factor,keys,states,log,steps:[...log.keys()],demo}
}

const padIDs = ['pc1','pc2']
let tape, position, inspecting=false, playing=false
let live = rig(), counter=0, current=live(counter++).slice(0,20)
let copy, serial=[0,0], keyHeld=new Set()
const canvas = $('scope'), ctx = canvas.getContext('2d')
let lastWave
function draw(wave) {
  lastWave=wave
  const w=Math.round(canvas.clientWidth*devicePixelRatio), h=Math.round(canvas.clientHeight*devicePixelRatio)
  if (canvas.width!==w || canvas.height!==h) { canvas.width=w; canvas.height=h }
  ctx.clearRect(0,0,w,h)
  ctx.strokeStyle='#213134'
  ctx.lineWidth=1
  ctx.beginPath()
  for(let i=1;i<12;i++){ctx.moveTo(w*i/12,0);ctx.lineTo(w*i/12,h)}
  for(let i=1;i<4;i++){ctx.moveTo(0,h*i/4);ctx.lineTo(w,h*i/4)}
  ctx.stroke()
  ctx.strokeStyle='#78ecd2'
  ctx.lineWidth=1.8*devicePixelRatio
  ctx.beginPath()
  let peak=0
  for (let i=0;i<wave.length;i++) {
    peak=Math.max(peak,Math.abs(wave[i]))
    ctx.lineTo(i*w/(wave.length-1), h/2-wave[i]*h/7800)
  }
  ctx.stroke()
  $('level').style.setProperty('--level', Math.min(100, peak*100/3700)+'%')
}
new ResizeObserver(() => lastWave && draw(lastWave)).observe(canvas)
const silence=new Int16Array(512)
function panel(s, label) {
  for (const [i,id] of padIDs.entries()) {
    const mask=s[18+i]
    pressed(id,mask)
    $(id).querySelector('strong').textContent=mask ? pitches[31-Math.clz32(mask)] : 'C4'
    $(id).disabled=!!current[7]
  }
  const voices=bitCount(s[18])+bitCount(s[19])
  $('voices').textContent=voices+' voice'+(voices===1?'':'s')
  pressed('usb',s[1]===1)
  pressed('tdm',s[1]===2)
  $('return').textContent=(s[12]===2?'TDM':'USB')+' return'
  $('scopeLabel').textContent=s[7]?'Muted':label
  $('gain').textContent=s[12]+'×'
  $('fader').textContent=100/s[13]+'%'
  $('ratio').textContent=$('net').textContent=(s[12]/s[13])+'×'
  $('copy').disabled=!copy || playing || !!current[7] || inspecting
  $('play').disabled=!!(current[7] || current[4])
  $('play').title=current[7]?'Press Resume to play':current[4]?'Release the live notes to play the demo':'Play the selected score'
  pressed('panic',current[7])
  $('panic').querySelector('span').textContent=current[7]?'Resume':'Panic'
  document.body.classList.toggle('muted',!!s[7])
}
function percent(k) {
  return 100*(k-tape.first)/(tape.last-tape.first)+'%'
}
function lanes() {
  let html=''
  for (const [pc,color] of ['amber','teal'].entries()) {
    html+='<div class="lane '+color+'">'
    let start, prior=0
    for(let k=tape.first;k<=tape.last+1;k++) {
      const now=tape.states[k]?.[18+pc] || 0
      if (prior===now) continue
      if(prior) {
        const name = pitches.filter((_,i)=> prior & (1<<i)).join('+')
        html+='<span class="note" style="left:'+percent(start)+';right:'+
          Math.max(0,100-parseFloat(percent(k)))+'%">'+(k-start>0.08*(tape.last-tape.first)?name:'')+'</span>'
      }
      start=k
      prior=now
    }
    html+='</div>'
  }
  for(const [k,rows] of tape.log) {
    if(rows.some(e=>['stale','duplicate','dropped','queued','rejected'].includes(e.result)))
      html+='<span class="mark fault" style="left:'+percent(k)+'"></span>'
    else if(rows.some(e=>['changed','silenced','resumed'].includes(e.result)))
      html+='<span class="mark" style="left:'+percent(k)+'"></span>'
  }
  $('lanes').innerHTML=html
}
function cursor(k) {
  position=k
  $('seek').value=k
  $('cursor').style.left=percent(k)
  $('clock').textContent='Slot '+k+'  ·  Frame '+k*frames
  const prior=tape.steps.filter(x=>x<=k).at(-1)
  $('detail').textContent=prior ? describe(tape.log.get(prior)) : 'Two players, one pitch. Step through the events or press play.'
  $('prev').disabled=!tape.steps.some(x=>x<k)
  $('next').disabled=!tape.steps.some(x=>x>k)
  for(const row of $('rows').children) row.dataset.active=+row.dataset.slot===prior
}
function inspect(k) {
  if(playing) stopDemo()
  cursor(k)
  if(current[4] || current[7]) return
  inspecting=true
  panel(tape.states[k],'Inspect')
  message('Inspecting slot '+k+' · Tap a pad to return to live playing.')
  draw(tape.keys.subarray(k*frames-256,k*frames+256))
}
function selectCase() {
  if(playing) stopDemo()
  tape=render($('scene').value)
  $('speed').textContent=tape.factor+'× slower · source frames'
  $('seek').min=tape.first
  $('seek').max=tape.last
  $('rows').replaceChildren()
  for(const [k,rows] of tape.log) for (const r of rows) {
    const tr=$('rows').insertRow()
    tr.dataset.slot=k
    const button=document.createElement('button')
    button.textContent=k
    button.onclick=()=>inspect(k)
    tr.insertCell().append(button)
    for (const value of [k*frames,r.pc,r.path,r.event,r.result,owners[r.gates]]) tr.insertCell().textContent=value
  }
  const stat=stats[tape.name]
  $('total').textContent=$('rows').children.length+' events · '+stat.stale+' stale · '+stat.duplicates+' duplicate'
  $('proof').textContent=(tape.name==='overtaken'?
    'Every packet arrived. A later pedal message arrived before the note-off. C4 stuck exactly as it did with a lost release. ':'')+
    'Native and WASM matched over 240,000 frames. Keys peak '+stat.peak+
    ', drive peak '+stat.drivePeak+'. '+(Number(stat.changedFromR48) ?
    stat.changedFromR48+' samples differ from the clean take after delaying the release.' :
    'The keys match the R48 '+stat.reference+' reference sample for sample.')+
    ' The demo solos the keys. The WAV keeps the original timing.'
  lanes()
  cursor(tape.first)
  if(!current[4] && !current[7]) {
    inspecting=false
    panel(current,'Preview')
    draw(tape.keys.subarray(70048,70560))
    message('Tap a pad to latch it, or hold A and L on your keyboard.')
  }
}
$('scene').onchange=selectCase
$('seek').oninput=e=>inspect(+e.target.value)
$('prev').onclick=()=>inspect(tape.steps.filter(x=>x<position).at(-1))
$('next').onclick=()=>inspect(tape.steps.find(x=>x>position))

// Audio starts only on a user gesture. The browser schedules PCM produced by
// the C++ engine. No Web MIDI, host inputs, microphone or network dependencies.
let audio, enabled=true, nextTime=0, start=0, animation
const scheduled=new Set()
function soundButton() {
  $('sound').innerHTML=icon(enabled?'sound':'silent')+(enabled?'Sound on':'Sound off')
  pressed('sound',enabled)
}
function enableAudio() {
  if(!enabled) return
  try {
    audio ||= new AudioContext({sampleRate:hz,latencyHint:'interactive'})
    if(audio.state==='suspended') audio.resume().catch(disableSound)
  } catch { disableSound() }
}
function disableSound() {
  enabled=false
  silenceNow()
  soundButton()
}
function silenceNow() {
  for (const source of scheduled) source.stop()
  scheduled.clear()
  nextTime=0
}
function schedule(pcm, when, offset=0) {
  const b=audio.createBuffer(1,pcm.length,hz)
  const data=b.getChannelData(0)
  for(let i=0;i<pcm.length;i++) data[i]=pcm[i]/32768
  const source=audio.createBufferSource()
  source.buffer=b
  source.connect(audio.destination)
  source.onended=()=>scheduled.delete(source)
  scheduled.add(source)
  source.start(when,offset)
}
$('sound').onclick=()=>{
  if(enabled) return disableSound()
  enabled=true
  enableAudio()
  soundButton()
  if(!enabled) return
  const offset=(performance.now()-start)/1000
  if(playing && offset<tape.demo.length/hz) schedule(tape.demo,audio.currentTime,offset)
}

// Live audio is prepared in short groups of slots. Keep every generated
// sample across control changes, including the release window.
function liveBlock(event) {
  const length=event ? frames : 768
  const pcm=new Int16Array(length)
  for(let i=0;i<length;i+=frames) {
    const s=live(counter++,event && [event])
    pcm.set(s.subarray(164,196),i)
    if(event) current=s.slice(0,22)
  }
  if(enabled && audio && !current[7]) {
    nextTime=Math.max(nextTime, audio.currentTime+.002)
    schedule(pcm,nextTime)
    nextTime+=pcm.length/hz
  }
  if(!event) draw(pcm.subarray(0,512))
}
function pump() {
  if(playing || !current[4]) return
  if(!enabled || !audio) return liveBlock()
  while(nextTime < audio.currentTime+.025) liveBlock()
}
setInterval(pump,12)
function stopDemo() {
  cancelAnimationFrame(animation)
  silenceNow()
  playing=false
  $('play').classList.remove('playing')
  $('play').innerHTML=icon('play')+'Play demo'
  panel(current,'Live')
  draw(silence)
  message('Live pads ready. Choose another replay or play your own pair.')
}
function beginLive() {
  if(playing) stopDemo()
  inspecting=false
}
function playFrame() {
  const frame=Math.floor((performance.now()-start)*hz/1000)
  if(frame>=tape.demo.length) {
    stopDemo()
    cursor(tape.last)
    if(tape.states[tape.last][4]) message('Replay ended with PC 2 still holding C4. Try Panic and resume next.')
    else message('Replay complete. Step through the log or try the switch yourself.')
    return
  }
  const k=tape.first+Math.floor(frame/(frames*tape.factor))
  if(position!==k) {
    cursor(k)
    const s=tape.states[k]
    panel(s,'Replay')
    message('Replay · '+(s[7]?'Muted':s[4]===3?'Both playing':s[4]?owners[s[4]]+' playing':'Keys up')+
      ' · '+s[10]+' stale · '+s[11]+' duplicate')
  }
  draw(tape.demo.subarray(frame,frame+512))
  animation=requestAnimationFrame(playFrame)
}
$('play').onclick=()=>{
  if(playing) return stopDemo()
  if(current[7] || current[4]) return
  beginLive()
  enableAudio()
  silenceNow()
  playing=true
  $('play').classList.add('playing')
  $('play').innerHTML=icon('stop')+'Stop demo'
  start=performance.now()
  position=-1
  if(enabled && audio) schedule(tape.demo,audio.currentTime)
  playFrame()
}
function key(pc, down) {
  if(current[7]) return
  beginLive()
  const i=pc-1
  if(down===undefined) down=!(current[4] & (1<<i))
  if(!!(current[4] & (1<<i))===down) return
  if(down) enableAudio()
  const e={pc, op:'send',path:pc===1?links[current[1]]:'TDM',gen:current[2+i],
    serial:++serial[i], midi:down?'903C60':'803C00'}
  if(pc===1 && down) copy={...e,op:'arrive'}
  liveBlock(e)
  panel(current,'Live')
  if(!current[4]) draw(silence)
  else pump()
  message('PC '+pc+(down?' struck':' released')+' C4. '+[
    'Both clear.', 'Only PC 1 holds.', 'Only PC 2 holds.', 'Both hold. Switch the route while they play.'
  ][current[4]])
}
function route(to) {
  beginLive()
  if(to!==current[1]) liveBlock({op:to===2?'move':'back'})
  else liveBlock({op:'none'})
  panel(current,'Live')
  if(!current[4]) draw(silence)
  message('PC 1 → '+links[to]+' · Revision '+current[0]+' · '+current[17]+' MIDI messages · Net unity')
}
function panic() {
  beginLive()
  const resume=!!current[7]
  silenceNow()
  keyHeld.clear()
  copy=null
  liveBlock({op:resume?'resume':'panic'})
  panel(current,'Live')
  draw(silence)
  message(resume?'Ready for a new strike.':'Panic cleared both players. Press Resume to play again.')
}
$('panic').onclick=panic
$('usb').onclick=()=>route(1)
$('tdm').onclick=()=>route(2)
$('copy').onclick=()=>{
  liveBlock(copy)
  message(copy.path+' attack ignored as '+results[current[20]]+'. No new voice.')
}
padIDs.forEach((id,i)=>{$(id).onclick=()=>key(i+1)})
const keys={KeyA:1,KeyL:2}
addEventListener('keydown',e=>{
  if(e.ctrlKey || e.metaKey || e.altKey || e.repeat) return
  if(e.code==='Escape' && !current[7]) return panic()
  const pc=keys[e.code]
  if(!pc || current[7] || e.target.tagName==='SELECT') return
  if(!(current[4] & (1<<(pc-1)))) {
    keyHeld.add(pc)
    key(pc,true)
  }
})
addEventListener('keyup',e=>{
  const pc=keys[e.code]
  if(keyHeld.delete(pc)) key(pc,false)
})
addEventListener('blur',()=>{
  for(const pc of keyHeld) key(pc,false)
  keyHeld.clear()
})
document.addEventListener('visibilitychange',()=>{
  if(document.hidden && (playing || current[4])) panic()
})

function download(filename, type, content) {
  const a=document.createElement('a')
  a.href=URL.createObjectURL(new Blob([content],{type}))
  a.download=filename
  a.click()
  setTimeout(()=>URL.revokeObjectURL(a.href),30000)
}
function wav(pcm) {
  const data=new ArrayBuffer(44+pcm.length*2)
  const dv=new DataView(data)
  const text=(at,s)=>new Uint8Array(data,at,s.length).set(new TextEncoder().encode(s))
  const short=(at,n)=>dv.setUint16(at,n,true)
  const word=(at,n)=>dv.setUint32(at,n,true)
  text(0,'RIFF')
  word(4,data.byteLength-8)
  text(8,'WAVEfmt ')
  word(16,16)
  short(20,1)
  short(22,1)
  word(24,hz)
  word(28,hz*2)
  short(32,2)
  short(34,16)
  text(36,'data')
  word(40,pcm.length*2)
  pcm.forEach((v,i)=>dv.setInt16(44+2*i,v,true))
  return data
}
$('wav').onclick=()=>download('unison-'+tape.name+'.wav','audio/wav',wav(tape.keys))
$('csv').onclick=()=>download('unison-events.csv','text/csv',eventCSV)
$('recipe').onclick=()=>download('unison-1.json','application/json',recipe)
if(location.protocol==='file:') {
  $('offline').remove()
  document.querySelector('.bay').remove()
}
soundButton()
selectCase()
