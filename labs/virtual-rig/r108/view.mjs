import {bar,cases,fields,hex,readBlock,records,render,stop,stride} from './trace.mjs'
import {soundToggle} from '../web/three/sound.js'

const el = id => document.getElementById(id)
const text = (id,value) => { el(id).textContent = value }
const locale = n => n.toLocaleString('en-US')
const instructions = {
  bank:['The last chord','The four live Reed keys overlap the recorded A4. At the start of bar eight the full bank reuses one of its four sample slots. The held notes continue.','Inspect chord',672000],
  flash:['No card available','The player rejects a truncated bank and uses nine shorter samples from flash. Compare the last chord with the full bank. All four live keys stay held.','Inspect chord',672000],
  synth:['Both banks unavailable','The synth plays the same score with no sampled attacks. Check the first D4, played 48 frames after the downbeat.','Inspect D4',48],
  panic:['A silent queue','Shift + Stop cuts the sound at frame 672,096. Original R101 keeps four releases queued. Three reach the mixer in silence. Switch to the R100 fix to see the queue clear immediately.','Inspect Panic',672096],
  loss:['Reconnect during a chord','Unplugging clears the APC keys and pedal. The recorded A4 continues. A new A4 arrives 48 frames later, and a release from the old session is refused.','Inspect reconnect',672096],
  pressure:['A lost pedal release','The 17th packet overflows the replay queue. The player retires 16 stale attacks and releases the old chord. A guest A4 still reaches Pad.','Inspect overflow',672096],
  late:['Too close to the downbeat','Delta answers 48 frames before bar eight. The player rejects the reply. The full bank performance continues sample for sample.','Inspect deadline',671952],
  answer:['Two extra notes','Delta answers 96 frames before bar eight. The simulated guest plays D5 and C6 on Pad. Compare the last bar with Late answer.','Inspect D5',690000]
}
const instruments = ['Kit','Bass','Reed','Pad','Lead','Bell','Pluck','Organ']
const colors = ['#ffae82','#d5b9ff','#78f3cd','#92ceff']
const palette = {1:'#8df3c8',2:'#ffb460',5:'#ff8077',8:'#fbb579',9:'#ff9559',13:'#ffdd78',
  21:'#7febac',29:'#76eccd',33:'#5bbdcc',37:'#56daee',49:'#699ee9',53:'#cc98ff'}
const crcTable = Uint32Array.from({length:256},(_,i)=>{
  let n=i
  for(let j=0;j<8;j++) n=(n>>>1) ^ ((n&1)?0xedb88320:0)
  return n
})
function crc(bytes) {
  let n=0xffffffff
  for(const byte of bytes) n=(n>>>8)^crcTable[(n^byte)&255]
  return hex((~n)>>>0)
}
function warn(message) {
  el('warning').hidden=false
  text('warning',message)
}

let take,rows,notes,pcm,lights,position=0,stamp,source,request=0,origin,begin
const audio = soundToggle({
  start(session){ session.output.gain.value=0.56; stamp=session },
  stop(){ stopSource(); stamp=undefined }, hide:true, warn,
  wake:event=>event.target.closest('#play')
})
function stopSource() {
  if (source) {
    source.stop()
    source.disconnect()
    source=undefined
  }
}
function pause() {
  request++
  cancelAnimationFrame(begin)
  stopSource()
  origin=undefined
  text('play','Play')
  el('play').classList.remove('running')
}
function tick() {
  const offset = source && stamp?.current() ? (stamp.context.currentTime-origin.clock)*48000 :
    (performance.now()-origin.time)*48
  const next=origin.frame+Math.max(0,Math.floor(offset))
  seek(Math.min(stop,next))
  if (next>=stop) pause()
  else begin=requestAnimationFrame(tick)
}
el('play').onclick=async()=>{
  if (origin) return pause()
  if (position===stop) seek(0)
  const ticket=++request
  if (audio.enabled) {
    audio.activate()
    await audio.ready
    if (ticket!==request || !audio.enabled) return
    if (stamp?.current()) {
      const c=stamp.context, buffer=c.createBuffer(1,stop,48000)
      const channel=buffer.getChannelData(0)
      for (let i=0;i<stop;i++) channel[i]=pcm[i]/32768
      source=c.createBufferSource()
      source.buffer=buffer
      source.connect(stamp.output)
      source.start(0,position/48000)
    }
  }
  origin={time:performance.now(),frame:position,clock:stamp?.context.currentTime}
  text('play','Pause')
  el('play').classList.add('running')
  tick()
}
window.addEventListener('pagehide',pause)
document.addEventListener('visibilitychange',()=>{ if (document.hidden) pause() })
el('rewind').onclick=()=>jump(0)
el('jump').onclick=()=>jump(instructions[el('take').value][3])
el('seek').oninput=e=>jump(e.target.valueAsNumber)
el('seek').onpointerdown=pause
el('status').onclick=()=>{el('evidence').open=true}
function jump(frame) { pause(); seek(frame) }
const tabs = Array.from({length:8},(_,i)=>{
  const button=document.createElement('button')
  button.textContent=i+1
  button.setAttribute('aria-label','Bar '+(i+1))
  button.onclick=()=>jump(i*bar)
  button.disabled=true
  el('bars').append(button)
  return button
})
const leds = Array.from({length:55},(_,i)=>{
  const cell=document.createElement('i')
  if (i<40) {
    cell.style.gridColumn=i%8+1
    cell.style.gridRow=1+Math.floor(i/8)
  } else if (i<48) {
    cell.style.gridColumn=i-39
    cell.style.gridRow=6
  } else if (i<53) {
    cell.style.gridColumn=9
    cell.style.gridRow=i-47
  }
  el('lamps').append(cell)
  return cell
})
const nearby=Array.from({length:5},()=>{
  const b=document.createElement('button')
  for (let i=0;i<4;i++) b.append(document.createElement('span'))
  el('events').append(b)
  return b
})
function draw() {
  if (!pcm) return
  const canvas=el('score'), scale=window.devicePixelRatio || 1
  const w=canvas.clientWidth,h=canvas.clientHeight
  canvas.width=Math.round(w*scale)
  canvas.height=Math.round(h*scale)
  const ctx=canvas.getContext('2d')
  ctx.scale(scale,scale)
  for(let i=0;i<8;i++) {
    ctx.fillStyle = i===4 || i===5 ? '#211e2c' : i%2 ? '#141b20' : '#101418'
    ctx.fillRect(i*w/8,0,w/8,h)
    for (let j=0;j<4;j++) {
      ctx.fillStyle=j?'#ffffff0b':'#ffffff21'
      ctx.fillRect((i+j/4)*w/8,0,1,h)
    }
  }
  ctx.fillStyle='#ffffff1a'
  ctx.fillRect(0,56,w,1)
  for(let t=0;t<4;t++) ctx.fillRect(0,112+t*23,w,1)
  // Same fixed scale on every take. Plot signed extrema, never normalized per bar.
  for(let x=0;x<w;x++) {
    let high=0,low=0
    for(let i=Math.floor(x*stop/w);i<Math.floor((x+1)*stop/w);i++) {
      high=Math.max(high,pcm[i])
      low=Math.min(low,pcm[i])
    }
    ctx.fillStyle=x>=w/2 && x<w*0.75?'#c5adf7':'#78f3cd'
    ctx.fillRect(x,56-high/300,.9,Math.max(1,(high-low)/300))
  }
  for(const [,f,,track,,status,,value] of notes) {
    if ((status>>4)!==9 || !value || track>=4) continue
    const size=4+value/10
    ctx.fillStyle=colors[track]
    ctx.fillRect(f*w/stop,112+track*23+(23-size)/2,Math.max(2,w/190),size)
  }
}
new ResizeObserver(draw).observe(el('track'))

let previous=-1,previousEvent=-1,previousLamp
function updateEvents(f) {
  let current=0
  while(current<notes.length && notes[current][1]<f) current++
  const start=Math.min(notes.length-nearby.length,Math.max(0,current-(notes[current]?.[1]===f?0:3)))
  if (start===previousEvent && nearby.every((b,i)=>b.classList.contains('current')===(notes[start+i][1]===f))) return
  previousEvent=start
  nearby.forEach((b,i)=>{
    const [,time,,track,src,status,key]=notes[start+i]
    const kind=({9:'On',8:'Off',11:'CC'})[status>>4] || 'MIDI'
    const from = src===1?'Guest':src>=12?'Live':src>=4?'Clip':'Keys'
    const data=[locale(time),instruments[track],from,kind+' '+key]
    data.forEach((v,k)=>{b.children[k].textContent=v})
    b.classList.toggle('current',time===f)
    b.onclick=()=>jump(time)
    b.title='Frame '+data[0]+' · source '+src
  })
}
function stateAt(f) {
  let lo=0,hi=take.blocks.length/stride
  const words=new Uint32Array(take.blocks.buffer)
  while (lo<hi) {
    const mid=(lo+hi)>>1
    if (words[mid*fields.length+1]<=f) lo=mid+1
    else hi=mid
  }
  return lo
}
function seek(f) {
  position=f
  el('head').style.left='calc('+100*f/stop+'% - 1px)'
  el('seek').value=f
  el('seek').setAttribute('aria-valuetext','Frame '+locale(f))
  text('frame','Frame '+locale(f))
  text('time',(f/48000).toFixed(3).padStart(6,'0'))
  updateEvents(f)
  const index=stateAt(f)
  if (index===previous) return
  previous=index
  const b=readBlock(take,index)
  tabs.forEach((tab,i)=>tab.setAttribute('aria-current',String(i===Math.min(7,Math.floor(f/bar)))))
  text('keys',b.liveKeys)
  text('clip',(b.held&64)?'Held':'Released')
  text('pedal',b.pedal?'Down':'Up')
  text('state',b.panic?'Panic':b.rec?'Clip record':b.playing?'Playing':'Stopped')
  text('pending',b.scheduled)
  text('active',b.samples+' / 4')
  text('mask','0x'+hex(b.held))
  if (b.lamps!==previousLamp) {
    previousLamp=b.lamps
    for (const [,time,i,,,note,value] of lights) {
      if(time>f) break
      const cell=leds[i]
      cell.style.background=value?(palette[value]||'#eee'):''
      cell.title='Note '+note+' · value '+value
    }
    const lit=leds.filter(cell=>cell.style.background).length
    text('lit',lit+' / 55 on')
    el('lamps').setAttribute('aria-label',lit+' of 55 APC lamps on')
    text('panelCRC',hex(b.lamps))
  }
}

function verify(key) {
  const wanted=nativeChecks[key]
  const bad=Object.keys(wanted).filter(k=>wanted[k]!==crc(take[k]))
  const [player,scenario,width]=key.split('/')
  const table=el('results')
  table.replaceChildren()
  const ref = scenario==='panic' ? player : 'stock'
  const baseline=nativeBars.filter(r=>r[0]===ref && r[1]===scenario)
  for (const [,,name,a,b,id,,,nativePeak,nativeCRC,,steals,count] of baseline) {
    const local=crc(take.mono.subarray(+a*2,+b*2))
    let maximum=0
    for(let i=+a;i<+b;i++) maximum=Math.max(maximum,Math.abs(pcm[i]))
    const tr=table.insertRow()
    for (const val of [name==='all'?'All':name,id,nativeCRC,local,locale(maximum),count,steals])
      tr.insertCell().textContent=val
    if (local!==nativeCRC || maximum!==+nativePeak) {
      tr.className='bad'
      bad.push('bar '+name)
    }
  }
  const last=readBlock(take,take.blocks.length/stride-1)
  text('summary','Mono CRC '+baseline.at(-1)[9]+' · Peak '+locale(+baseline.at(-1)[8]))
  text('total',notes.length+' delivered')
  el('status').dataset.ok=String(!bad.length)
  text('status',bad.length?'Check mismatch':'✓ Native match')
  text('proof',(bad.length?'Mismatch in '+bad.join(', ')+'. ':'All four checksums match the native run. ')+
    (width==='64'?'The diagnostic splits 64-frame blocks at control events to preserve their original times. ':'Each block spans one millisecond. ')+
    'Readouts show the end of the selected block. The event list keeps exact sample times.')
  text('counters',last.flashHits+' flash attacks · '+last.sdHits+' full-bank attacks · '+last.drops+' lost packets · '+
    last.stale+' stale packets · '+last.refused+' refused packets · '+last.blocked+' blocked by Panic')
}

const engines={}
async function refresh(reset) {
  pause()
  const player=el('player').value,width=el('width').value,scenario=el('take').value
  const controls=document.querySelectorAll('button:not([data-sound]), select, input')
  controls.forEach(b=>b.disabled=true)
  text('status','Rendering…')
  await new Promise(resolve=>requestAnimationFrame(()=>setTimeout(resolve,0)))
  try {
    engines[player] ||= await players[player]()
    take=render(engines[player],cases.indexOf(scenario),Number(width))
    rows=records(take)
    notes=rows.filter(r=>r[0]==='N')
    lights=rows.filter(r=>r[0]==='L')
    pcm=new Int16Array(take.mono.buffer)
    previous=previousEvent=-1
    previousLamp=undefined
    const [moment,explain,jumpLabel]=instructions[scenario]
    text('moment',moment)
    text('explain',explain)
    text('jump',jumpLabel)
    verify([player,scenario,width].join('/'))
    draw()
    seek(reset?0:position)
    controls.forEach(b=>b.disabled=false)
    document.querySelector('[data-sound]').disabled=false
  } catch (e) {
    text('status','Replay unavailable')
    warn('The local render failed. Reload the page in a browser with WebAssembly enabled.')
    console.error(e)
  }
}
el('player').onchange=el('width').onchange=()=>refresh(false)
el('take').onchange=()=>refresh(true)
refresh(true)
