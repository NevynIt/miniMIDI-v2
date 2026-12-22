const el=id=>document.getElementById(id)
const statusText=msg=>el('status').textContent=msg
if(location.protocol==='file:')el('rig').hidden=true
const decode=str=>Uint8Array.from(atob(str),ch=>ch.charCodeAt(0))
const file=decode(archive[0])
const spans=[
  ['Input',0,'#83deff','Keyboard, piano split and kit'],
  ['Steps',24000,'#c7abff','Two views on one transport'],
  ['Print',96000,'#ffc586','Record instruments and samples'],
  ['Tape',144000,'#78f3cd','Original loop with the rack empty'],
  ['Overdub',192000,'#f99cb4','Add Velvet over the loop'],
  ['Replay',240000,'#78f3cd','Overdub with the rack empty'],
  ['Panic',288000,'#ffc586','Recover and play a fresh note'],
  ['Recall',304000,'#f99cb4','Reload the overdub'],
  ['Undo',352000,'#78f3cd','Restore the first take']]
const end=400000
let test,live,pcm,events,animation=0,source,session,run=0
function halt(){
  ++run
  cancelAnimationFrame(animation)
  if(source){source.stop();source.disconnect();source=null}
  el('stop').disabled=true
}
const sound=soundToggle({hide:true,wake:e=>!!e.target.closest('#play,#parts'),warn:statusText,
  start(s){session=s},stop(){session=null;halt()}})
function show(frame){
  let i=spans.findLastIndex(row=>row[1]<=frame)
  el('chapter').textContent=spans[i][3]
  el('cursor').style.left=(100*frame/end)+'%'
  el('stamp').textContent=(frame/48000).toFixed(2)+' / 8.33 s'
  let j=events.findLastIndex(e=>e[0]<=frame)
  let text='Digital silence'
  if(frame>=304000)text='Saved take '+(frame<352000?'2':'1')+' · tape only'
  else if(i===3||i===5)text='Rack empty · tape only'
  else if(j>=0){
    const [t,c,s,n,v]=events[j]
    text='Frame '+t+' · Slot '+c+' · '+(s===144?'On':s===128?'Off':'CC')+' '+n+' · '+v
  }
  el('event').textContent=text
}
async function play(i=-1){
  halt()
  const token=run
  const from=i<0?0:spans[i][1],to=i<0?end:spans[i+1]?.[1]||end
  show(from)
  el('stop').disabled=false
  if(sound.enabled)sound.activate()
  await sound.ready?.catch(()=>{})
  if(token!==run)return
  let clock=()=>performance.now()/1000
  if(session?.current()){
    const ctx=session.context
    source=ctx.createBufferSource()
    const buf=ctx.createBuffer(2,to-from,48000)
    for(let s=0;s<2;s++){
      const channel=buf.getChannelData(s)
      for(let j=from;j<to;j++)channel[j-from]=pcm[j*2+s]/32768
    }
    source.buffer=buf
    source.connect(session.output)
    source.start()
    clock=()=>ctx.currentTime
  }
  const start=clock()
  function update(){
    if(token!==run)return
    const f=from+Math.floor((clock()-start)*48000)
    show(Math.min(to-1,f))
    if(f<to)animation=requestAnimationFrame(update)
    else halt()
  }
  update()
}
function draw(){
  const c=el('wave'),ctx=c.getContext('2d')
  ctx.clearRect(0,0,c.width,c.height)
  for(let i=0;i<c.width;i++){
    const start=i*250
    ctx.fillStyle=spans.findLast(row=>row[1]<=start)[2]
    for(let s=0;s<2;s++){
      let m=0
      for(let j=start;j<start+250;j++)m=Math.max(m,Math.abs(pcm[2*j+s]))
      const h=Math.max(1,Math.sqrt(m/10000)*49)
      ctx.fillRect(i,51+s*102-h,1,2*h)
    }
  }
}
function jump(step){
  if(!live.command(6,step))throw Error('Seek refused')
  const h=live.positionOf(2,4),start=(h>>8)&255,current=h&255
  const check=live.positionOf(2,32)
  if((check&65535)!==current)throw Error('Views disagree')
  el('position').textContent='Step '+(current+1)+' · Beat '+((h>>16&255)+1)
  el('range').textContent=(start+1)+'–'+(start+4)
  for(const [id,view] of [['short',0],['long',1]]){
    const packet=live.paint(view)
    const lights=new Uint8Array(live.memory.buffer,packet,220)
    for(const [j,key] of Array.from(el(id).children).entries()){
      const idx=view?j+8:j*8+2
      const on=lights[idx*4+3]===3
      if(!view)key.textContent=start+j+1
      else key.setAttribute('aria-pressed',String(on))
      key.classList.toggle('on',on)
    }
  }
}
function download(name,data){
  const a=document.createElement('a')
  a.href=URL.createObjectURL(new Blob([data]))
  a.download=name;a.click()
  setTimeout(()=>URL.revokeObjectURL(a.href),3000)
}
function wav(){
  const data=new Uint8Array(44+pcm.byteLength),v=new DataView(data.buffer)
  for(const [off,s] of [[0,'RIFF'],[8,'WAVEfmt '],[36,'data']])data.set(new TextEncoder().encode(s),off)
  for(const [off,x] of [[4,data.length-8],[16,16],[24,48000],[28,192000],[40,pcm.byteLength]])v.setUint32(off,x,true)
  for(const [off,x] of [[20,1],[22,2],[32,4],[34,16]])v.setUint16(off,x,true)
  data.set(new Uint8Array(pcm.buffer,pcm.byteOffset,pcm.byteLength),44)
  download('Crossing.wav',data)
}
function replay(){
  halt()
  const size=+el('chunk').value
  new Uint8Array(test.memory.buffer,test.input(),file.length).set(file)
  const rc=test.start(file.length,size)
  if(rc){statusText('Replay stopped · check '+rc);return}
  pcm=new Int16Array(test.memory.buffer,test.audio(),end*2)
  const trace=new DataView(test.memory.buffer,test.trace(),test.rows()*12)
  events=Array.from({length:test.rows()},(_,j)=>[trace.getUint32(j*12,true),
    ...[8,9,10,11].map(k=>trace.getUint8(j*12+k))])
  draw()
  show(0)
  statusText('6 checks passed · '+test.rows()+' events')
  el('checks').textContent='Block size '+size+'. Printed loop and overdub each replayed exactly after unload. Panic cleared the sound. Reopening kept all nine score rows and both takes.'
}
async function load(data){
  const {instance:{exports:x}}=await WebAssembly.instantiate(decode(data),{})
  x._initialize()
  return x
}
try{
  [test,live]=await Promise.all(archive.slice(1).map(load))
  new Uint8Array(live.memory.buffer,live.staging(),file.length).set(file)
  if(!live.openProject(file.length))throw Error('Project refused')
  for(let i=0;i<2;i++){
    const role=103+3*i,t=live.connectPort(role)
    for(const n of [98,i?27:36])for(const v of [127,0])
      if(!live.midi(role,t,v?144:128,n,v))throw Error('Panel refused')
  }
  live.command(3,1)
  function key(id,label,action){
    const k=document.createElement(action?'button':'span')
    if(action)k.onclick=action
    k.textContent=label
    el(id).append(k)
    return k
  }
  for(let i=0;i<4;i++)key('short','')
  for(let i=0;i<32;i++)key('long',i+1,()=>jump(i))
  for(let i of [4,5,8,9,32,1])key('jumps','→ '+i,()=>jump(i-1))
  jump(3)
  spans.forEach(([name,_,color],i)=>key('parts',name,()=>play(i)).style.setProperty('--hue',color))
  el('play').onclick=()=>play()
  el('stop').onclick=halt
  el('run').onclick=replay
  el('save').onclick=()=>download('Crossing.mmp',file)
  el('after').onclick=()=>download('After.mmp',new Uint8Array(test.memory.buffer,test.output(),test.sizeOut()))
  el('wav').onclick=wav
  for(const k of document.querySelectorAll('button'))k.disabled=false
  replay()
}catch(e){statusText(e.message);console.error(e)}
