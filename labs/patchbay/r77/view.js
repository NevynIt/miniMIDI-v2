const $ = id => document.getElementById(id)
const spec = JSON.parse(recipe)
const {hz, framesPerSlot:frames, slots} = spec
const types = ['send','arrive','drop','queue']
const edits = 'none move detach attach panic resume back reject boost clean'.split(' ')
const results = 'none attack release sustained pedal stale duplicate orphan muted full invalid changed dropped silenced resumed queued held overflow gap expired cancelled history-full'.split(' ')
const links = ['offline','USB','TDM']
const note = ['C4','C♯','D4','D♯','E4','F4','F♯','G4']
const parseModule = data => new WebAssembly.Module(Uint8Array.from(atob(data),c=>c.charCodeAt(0)))
const binaries = [parseModule(oldWasm),parseModule(newWasm)]
const selected = ()=>$('scene').value
const pressed = (id,on)=>$(id).setAttribute('aria-pressed',!!on)
const setText = (id,value)=>$(id).textContent=value
const wait = n=>(n*frames*1000/hz).toFixed(2)+' ms'
function engine(which) {
  const api = new WebAssembly.Instance(binaries[which]).exports
  api._initialize()
  const data = new Uint32Array(api.memory.buffer,api.inputs(),91)
  return (slot,events)=>{
    data.fill(0)
    data[0]=slot
    if(events) for(const e of events) {
      if(e.midi) data.set([types.indexOf(e.op),e.pc,links.indexOf(e.path),e.gen,e.serial,
                           parseInt(e.midi,16),e.due||0],3+7*data[2]++)
      else data[1]=edits.indexOf(e.op)
    }
    const addr=api.step()
    if(!addr) throw Error('Rejected input at slot '+slot)
    return new Int32Array(api.memory.buffer,addr,which ? 489 : 196)
  }
}
function performanceData() {
  const name=selected(), delay=+$('delay').value, dropped=$('drop').checked
  const score=spec.cases[name].map(e=>({...e}))
  if(name==='overtaken') {
    const off=score.find(e=>e.op==='queue')
    off.op=dropped?'drop':delay===0?'send':'queue'
    off.due=off.slot+delay
  }
  const first=score[0].slot-5,last=score.at(-1).slot+40
  const factor=last-first>250 ? 16 : 54
  const bySlot=new Map(), due=new Map()
  for (const e of score) {
    if(!bySlot.has(e.slot)) bySlot.set(e.slot,[])
    bySlot.get(e.slot).push(e)
    if(e.op==='queue') due.set(e.due,{...e,slot:e.due,op:'arrive'})
    if(e.op==='panic') for(const k of due.keys()) if(k>=e.slot) due.delete(k)
  }
  return {name,first,last,factor,bySlot,due,delay,dropped}
}
function keyText(midi) {
  if(!midi) return '—'
  if(midi.startsWith('B0')) return 'Pedal '+(midi.endsWith('00')?'up':'down')
  return note[parseInt(midi.slice(2,4),16)-60]+
    (midi[0]==='8'||midi.endsWith('00')?' off':' on')
}
const editName={move:'Switch to TDM',back:'Switch to USB',panic:'Panic',resume:'Resume',
                reject:'Invalid fader',detach:'Unplug PC 1',attach:'Reconnect'}
function render(t) {
  const rigs=[engine(0),engine(1)]
  t.states=[]
  t.log=new Map()
  t.keys=[new Int16Array(slots*frames),new Int16Array(slots*frames)]
  for(let k=0;k<slots;k++) {
    const entries=t.bySlot.get(k)
    const a=rigs[0](k,entries),b=rigs[1](k,entries)
    t.keys[0].set(a.subarray(164,196),k*frames)
    t.keys[1].set(b.subarray(164,196),k*frames)
    if(k<t.first || k>t.last) continue
    t.states[k]=[a.slice(18,20),b.slice(18,20),b[198]+b[199]]
    if(!entries && !t.due.has(k) && !b[200]) continue
    const list=[...(entries||[])]
    if(t.due.has(k)) list.unshift(t.due.get(k))
    const actions=[]
    for(let i=0;i<b[200];i++) {
      const [pc,serial,gen,path,midi,res,gates,lag,skipped]=b.subarray(201+i*9,210+i*9)
      actions.push({pc,serial,lag,result:results[res],skipped})
    }
    let i=0
    const events=list.map(e=>{
      if(!e.midi) {
        const status={panic:'silenced',resume:'resumed',reject:'rejected'}[e.op]||'changed'
        return {...e,text:editName[e.op],old:status,now:status}
      }
      const j=20+i++*2
      return {...e,text:keyText(e.midi),old:results[a[j]],now:results[b[j]]}
    })
    if(i!==b[16] || i!==a[16]) throw Error('Arrival count at '+k)
    t.log.set(k,{events,actions})
  }
  t.steps=[...t.log.keys()]
  // Repeat only the render frames between score events. The transport and
  // deadline see the original slot number even in the slow performance.
  const length=(t.last-t.first+1)*frames*t.factor
  t.demo=binaries.map((_,side)=>{
    const synth=engine(side), pcm=new Int16Array(length)
    let pos=0
    for(let k=t.first;k<=t.last;k++) for(let i=0;i<t.factor;i++) {
      const rendered=synth(k,i===0?t.bySlot.get(k):undefined)
      if(rendered[18]!==t.states[k][side][0] || rendered[19]!==t.states[k][side][1])
        throw Error('Playback diverged at slot '+k)
      pcm.set(rendered.subarray(164,196),pos)
      pos+=frames
    }
    return pcm
  })
  return t
}

const scope=$('scope'), ctx=scope.getContext('2d')
let take, position, focusSlot
function draw() {
  if(!take) return
  const w=scope.clientWidth,h=scope.clientHeight
  const ratio=devicePixelRatio
  scope.width=Math.round(w*ratio)
  scope.height=Math.round(h*ratio)
  ctx.scale(ratio,ratio)
  const {first,last,demo,states}=take
  ctx.lineWidth=1
  for(let i=1;i<20;i++) {
    ctx.fillStyle=i%5?'#ffffff0d':'#ffffff21'
    ctx.fillRect(Math.floor(w*i/20),0,1,h)
  }
  ctx.fillStyle='#41474d'
  ctx.fillRect(0,h/2,w,1)
  for(const [side,color] of ['#ff986e','#6fe4c2'].entries()) {
    const pcm=demo[side]
    const y=h*(.25+.5*side)-7
    ctx.fillStyle=color
    ctx.globalAlpha=.3
    ctx.fillRect(0,y,w,1)
    ctx.globalAlpha=1
    // Peak envelope of the actual PCM. Each column covers the same time
    // in both takes, scaled against the same fixed amplitude.
    for(let px=0;px<w;px+=2.6) {
      let peak=0
      for(let j=Math.floor(px*pcm.length/w);j<Math.min(pcm.length,(px+2.6)*pcm.length/w);j++)
        peak=Math.max(peak,Math.abs(pcm[j]))
      const v=h*.175*peak/3200
      if(v>0) ctx.fillRect(px,y-v,1.9,2*v)
    }
    // Two thin bars underneath each waveform show C4 ownership per source.
    for(const src of [0,1]) {
      const yy=h*(side+1)/2-18+src*6
      ctx.fillStyle='#252b30'
      ctx.fillRect(0,yy,w,3)
      ctx.fillStyle=color
      ctx.globalAlpha=src ? .9 : .62
      for(let k=first;k<=last;k++) if(states[k][side][src]&1) {
        const x=Math.floor(w*(k-first)/(last-first+1))
        ctx.fillRect(x,yy,Math.ceil(w*(k-first+1)/(last-first+1))-x,3)
      }
      ctx.globalAlpha=1
    }
  }
  for(const [k,{events,actions}] of take.log) {
    if(!actions.some(e=>e.result==='gap') && !events.some(e=>e.op==='queue'||e.op==='drop'||e.old!==e.now)) continue
    ctx.fillStyle='#ffedbd90'
    const x=(k-first)*w/(last-first)
    for(let j=0;j<h;j+=8) ctx.fillRect(x,j,1,4)
  }
}
new ResizeObserver(draw).observe(scope)
function sounding(masks) {
  const groups=[]
  for(let i=0;i<2;i++) if(masks[i]) groups.push(note.filter((_,k)=>masks[i]&(1<<k)).join('+'))
  return groups.length===2 && groups[0]===groups[1]?'2 × '+groups[0] :
    groups.length>0 ? groups.join(' + ') : 'Keys clear'
}
function explain(slot) {
  if(slot===undefined) return ['Ready','Each player starts with a clean input.','Each player has four waiting positions.']
  const {events,actions}=take.log.get(slot)
  const gap=actions.find(a=>a.result==='gap')
  const waited=actions.find(a=>a.lag && a.result==='pedal')
  const e=events[0]
  if(gap) return ['Gap timed out','A later message already passed the missing release.',
    'PC '+gap.pc+' skipped serial '+gap.serial+' after 16 slots. The missing release leaves C4 held.']
  if(waited) return ['C4 release arrives',
    e.old==='stale'?'The old link was retired. Its note-off is rejected and C4 stays on.':
    'Pedal-up arrived first. The original receiver rejects the note-off as a duplicate. C4 sticks.',
    'Release first, pedal second. C4 clears. Only the pedal waited ('+wait(waited.lag)+').']
  if(!e) return ['Waiting events','Original input in arrival order.','The waiting events can now run.']
  if(events.length===2 && events.every(x=>x.now==='attack'))
    return ['Two C4s','USB and TDM both strike C4.','Each player owns a separate voice at the same pitch.']
  if(events.some(x=>x.pc===2 && x.midi==='904360') && ['forward','reverse'].includes(take.name))
    return ['PC 2 plays G4','PC 1 already lifted the pedal.','G4 plays immediately while PC 1’s pedal waits.']
  if(e.now==='held') return [e.text+' arrives','Serial '+e.serial+' runs immediately, ahead of the missing event.',
    'PC '+e.pc+' waits for its earlier message. The other player can still play.']
  if(e.now==='queued') return ['Release in transit','The note-off is still on the '+e.path+' link.',
    'The receiver has no evidence of a gap yet. Nothing waits.']
  if(e.now==='expired') return ['Expired release','A rejects the earlier serial as a duplicate.',
    'The wait expired in the previous slot. A late release could cut a newer note, so B ignores it.']
  if(e.now==='overflow') return ['Four events waiting','A accepts serial '+e.serial+' immediately.',
    'The fifth event gets an explicit refusal. The missing head can still enter.']
  if(e.now==='dropped') return ['Note-off lost','The wire drops the release. C4 stays held.',
    'Only a later serial can expose the loss. Neither player receives an invented note-off.']
  if(e.op==='detach') return ['PC 1 disconnects','The instrument clears PC 1’s voices.',
    'PC 1’s pending messages clear too. PC 2 keeps playing.']
  if(e.op==='panic') return ['Panic','The synth clears voices and stops.','Both queues clear. Resume waits for a new strike.']
  if(e.op==='move'||e.op==='back') return [e.text,'The active cable changes without sending any MIDI.',
    'The previous path can deliver only its outstanding serials.']
  if(e.now==='stale'||e.now==='duplicate') return [e.text+' ignored',
    'Classified as '+e.old+' on '+e.path+'.','Classified as '+e.now+'. No waiting slot or new voice needed.']
  const who=e.pc?'PC '+e.pc+' · ':''
  return [who+e.text,'Original result · '+e.old+'.',
    e.now==='attack'?'The strike plays immediately.':'Ordered result · '+e.now+'.']
}
function cursor(k) {
  position=k
  $('seek').value=k
  $('cursor').style.left=((k-take.first)*100/(take.last-take.first))+'%'
  const [a,b,depth]=take.states[k]
  setText('oldNotes',sounding(a))
  setText('newNotes',sounding(b))
  setText('stamp','Slot '+k+' · Frame '+k*frames)
  setText('waiting',depth?depth+' waiting':'Queue empty')
  const prior=take.steps.filter(x=>x<=k).at(-1)
  $('prev').disabled=!take.steps.some(x=>x<k)
  $('next').disabled=!take.steps.some(x=>x>k)
  if(prior!==focusSlot) {
    focusSlot=prior
    const info=explain(prior)
    setText('event',info[0])
    setText('before',info[1])
    setText('after',info[2])
    for(const tr of $('rows').children) tr.dataset.active=+tr.dataset.slot===prior
  }
}

const descriptions={
  forward:'PC 1 sends its release on USB. Its pedal travels over TDM while PC 2 plays G4. Listen for C4 after G4 ends.',
  reverse:'PC 1 sends its release on TDM before switching back to USB. PC 2 plays G4 while PC 1 waits.',
  deadline:'The release arrives in the final allowed slot. Both events run in order.',
  expired:'One more slot makes the difference. The receiver has already retired the missing serial.',
  loss:'The note-off never arrives. A later pedal reveals the gap. After 16 slots the pedal can proceed.',
  burst:'Four later messages wait. A fifth is refused and retried. The missing release always has room.',
  clear:'Panic clears a delayed release and a waiting pedal. Resume accepts a fresh strike.',
  unplug:'Disconnect PC 1 with a pedal waiting. PC 2 keeps its C4, and the old release cannot cut the new strike.',
  pair:'Both C4s hold through the switch. Lift one key at a time.',
  stale:'Reject old USB traffic and an attack already played on the new link.',
  stuck:'The wire loses C4 off. In B, G4 on and off wait behind the gap and run in the same slot. The short G4 disappears.',
  late:'A release arrives 13 slots late with no later traffic. Neither receiver adds a delay.',
  pedal:'Each source has its own sustain pedal. PC 1 disconnects while PC 2 keeps holding.',
  panic:'Panic silences both players. Resume waits for a new note.',
  roundtrip:'A bad fader edit fails. An old USB generation is rejected after the return to USB.',
  fixed:'A reference performance with both players on their original links.'
}
const intros=$('intro').textContent
let csv,locked=false,run=null,audio,sound=true,animation
function logRows() {
  $('rows').replaceChildren()
  const records=[['slot','frame','pc','arrival','before','after','applied']]
  for(const [k,{events,actions}] of take.log) {
    const list=events.length?events:[{}]
    list.forEach((e,i)=>{
      const commits=i?'':actions.map(a=>'P'+a.pc+' #'+a.serial+' '+a.result+
        (a.lag?' (+'+a.lag+')':'')).join(' → ')
      const cells=[k,k*frames,e.pc?'PC '+e.pc:'—',e.pc?e.path+' #'+e.serial+' '+e.text:
        e.text||'Deadline',e.old||'—',e.now||'—',commits||'—']
      records.push(cells)
      const row=$('rows').insertRow()
      row.dataset.slot=k
      const button=document.createElement('button')
      button.textContent=k
      button.onclick=()=>inspect(k)
      row.insertCell().append(button)
      cells.slice(1).forEach(text=>row.insertCell().textContent=text)
    })
  }
  csv=records.map(r=>r.join(',')).join('\n')+'\n'
  setText('count',String(records.length-1)+' rows · waits in slots')
}
function refresh() {
  stop()
  const custom=selected()==='overtaken'
  $('delayArea').hidden=!custom
  $('description').hidden=custom
  setText('description',descriptions[selected()]||'')
  document.querySelector('#control h2').textContent=custom?'Note-off delay':'What to listen for'
  $('delay').disabled=$('drop').checked
  take=render(performanceData())
  const {first,last,factor,name,dropped,delay}=take
  setText('ms',dropped?'Lost':wait(delay))
  setText('slots',dropped?'No arrival':delay+' slots')
  setText('speed',factor+'× slower · original pitch')
  $('seek').min=first
  $('seek').max=last
  $('seek').disabled=locked
  setText('intro',!custom?'Compare the same MIDI performance on both receivers, then step through the events.':
    dropped?'The release never arrives. Listen for C4 under the next phrase in both takes.':
    delay<=5?'The release arrives before pedal-up. Both receivers play the same phrase.':
    delay>21?'The release misses the deadline. Both receivers keep C4 sounding.':intros)
  const changed=custom && (dropped||delay!==13)
  setText('proof',(changed?'You changed the score. The waveforms and log are live WASM results.':
    'Native and WASM matched all 240,000 frames per receiver for this score.')+
    ' The bars below each waveform show C4 held by PC 1 and PC 2. WAVs contain the keys at original speed.')
  logRows()
  draw()
  focusSlot=null
  const choose={overtaken:dropped||delay>21?2261:2240+delay,forward:2205,reverse:2205,
    burst:2248,expired:2262,loss:2261,deadline:2261,clear:2204,unplug:2204,stale:2201,
    stuck:2417,panic:2260,late:2223,pedal:2220,roundtrip:2200,fixed:2210}
  cursor(choose[name]||2197)
  if(locked) setText('hint','Panic · Press Resume to play again.')
}
function inspect(k) {
  stop()
  cursor(k)
}
$('scene').onchange=refresh
$('drop').onchange=refresh
$('delay').oninput=refresh
$('reset').onclick=()=>{
  $('scene').value='overtaken'
  $('drop').checked=false
  $('delay').value=13
  refresh()
}
$('prev').onclick=()=>inspect(take.steps.filter(x=>x<position).at(-1))
$('next').onclick=()=>inspect(take.steps.find(x=>x>position))
$('seek').oninput=e=>inspect(+e.target.value)

// The only audio source is the local WASM render. There is no hardware
// control and no audio starts before the player asks to hear a take.
function buttons(side=-1) {
  for(const [i,id] of ['a','b'].entries()) {
    pressed(id,i===side)
    $(id).querySelector('use').setAttribute('href',i===side?'#stopIcon':'#playIcon')
  }
  $('play').classList.toggle('playing',!!run)
  $('play').innerHTML='<svg class="icon"><use href="#'+(run?'stop':'play')+'Icon"/></svg>'+
    (run?'Stop':'Play A then B')
}
function toggleSound() {
  sound=!sound
  pressed('sound',sound)
  document.querySelector('#sound span').textContent=sound?'Sound on':'Sound off'
  if(run?.node && !sound) {
    run.node.stop()
    run.node=null
  } else if(sound && run) schedule()
}
function schedule() {
  if(!sound) return
  try {
    audio ||= new AudioContext({sampleRate:hz,latencyHint:'interactive'})
    if(audio.state==='suspended') audio.resume().catch(()=>{if(sound)toggleSound()})
    const offset=Math.max(0,(performance.now()-run.start)/1000)
    if(offset>=run.pcm.length/hz) return
    const node=audio.createBufferSource(), buffer=audio.createBuffer(1,run.pcm.length,hz)
    const channel=buffer.getChannelData(0)
    for(let i=0;i<channel.length;i++) channel[i]=run.pcm[i]/32768
    node.buffer=buffer
    node.connect(audio.destination)
    node.start(0,offset)
    run.node=node
  } catch { if(sound) toggleSound() }
}
function stop() {
  cancelAnimationFrame(animation)
  if(run?.node) run.node.stop()
  run=null
  buttons()
  setText('hint',locked?'Panic · Press Resume to play again.':'Press A or B to solo. Drag to inspect.')
}
function animate() {
  const pos=Math.floor((performance.now()-run.start)*hz/1000)
  if(pos>=run.pcm.length) {
    stop()
    cursor(take.last)
    setText('hint','End of phrase · Try another take.')
    return
  }
  const bStart=take.demo[0].length+Math.round(.28*hz)
  const second=run.both && pos>=bStart
  const side=second?1:run.initial
  if(side!==run.visible) {
    run.visible=side
    buttons(side)
    setText('hint',side?'B · Ordered delivery':'A · Original delivery')
  }
  const k=Math.min(take.last,take.first+Math.floor((second?pos-bStart:pos)/(frames*take.factor)))
  if(k!==position) cursor(k)
  animation=requestAnimationFrame(animate)
}
function play(side) {
  if(locked) return
  if(run && (side===2 || run.visible===side)) return stop()
  stop()
  let pcm
  if(side===2) {
    pcm=new Int16Array(take.demo[0].length*2+Math.round(.28*hz))
    pcm.set(take.demo[0])
    pcm.set(take.demo[1],pcm.length-take.demo[1].length)
  } else pcm=take.demo[side]
  run={pcm,both:side===2,initial:side%2,start:performance.now()}
  schedule()
  animate()
}
function panic() {
  locked=!locked
  stop()
  for(const id of ['play','a','b','seek']) $(id).disabled=locked
  pressed('panic',locked)
  document.querySelector('#panic span').textContent=locked?'Resume':'Panic'
}
$('sound').onclick=toggleSound
$('panic').onclick=panic
$('a').onclick=()=>play(0)
$('b').onclick=()=>play(1)
$('play').onclick=()=>play(2)
addEventListener('keydown',e=>{
  if(e.ctrlKey||e.altKey||e.metaKey||e.repeat) return
  if(e.code==='Escape' && !locked) return panic()
  if(e.code==='KeyA') play(0)
  if(e.code==='KeyB') play(1)
  if(e.code==='Space' && e.target===document.body) { e.preventDefault();play(2) }
})
document.addEventListener('visibilitychange',()=>{if(document.hidden && run) stop()})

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
$('wavA').onclick=()=>download('A-'+take.name+'.wav','audio/wav',wav(take.keys[0]))
$('wavB').onclick=()=>download('B-'+take.name+'.wav','audio/wav',wav(take.keys[1]))
$('csv').onclick=()=>download('release-'+take.name+'.csv','text/csv',csv)
$('recipe').onclick=()=>download('ordered-1.json','application/json',recipe)
if(location.protocol==='file:') {
  $('offline').remove()
  document.querySelectorAll('.bay').forEach(a=>a.remove())
}
refresh()
