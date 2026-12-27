const $=id=>document.getElementById(id)
const rack=new WebAssembly.Instance(new WebAssembly.Module(Uint8Array.from(atob('@@WASM@@'),c=>c.charCodeAt(0)))).exports
rack._initialize()
const rows=new Int16Array(rack.memory.buffer,rack.buffer(),480)
const N=192000, step=12000
const voice=new Int16Array(N), kick=new Int16Array(N)
const notes=[50,57,62,65,64,57,53,60,46,53,60,65,48,55,64,67]
const rhythm='1011011010110101'
for(let n=0;n<N;n++){
  const t=n%step/48000, u=n%24000/48000
  const p=2*Math.PI*440*2**((notes[Math.floor(n/step)]-69)/12)*t
  voice[n]=(Math.sin(p)+.45*Math.sin(2*p)+.22*Math.sin(3*p))*7500*Math.exp(-21*t)*Math.min(1,t*500)
  kick[n]=9900*Math.sin(2*Math.PI*(52*u+2.6*(1-Math.exp(-45*u))))*Math.exp(-15*u)
}
const knobs=['Level','Pan','Room','Echo','Duck'],defaults=[85,64,70,88,100]
const params=knobs.map((k,i)=>{
  const label=document.createElement('label')
  label.innerHTML=k+'<output></output><input type="range" min="0" max="127" value="'+defaults[i]+'">'
  $('strips').append(label)
  const input=label.querySelector('input')
  input.oninput=render
  return input
})
function toggle(el,on){el.setAttribute('aria-pressed',String(on))}
function active(el){return el.getAttribute('aria-pressed')==='true'}
const pads=notes.map((n,i)=>{
  const pad=document.createElement('button')
  pad.textContent=['C','C♯','D','E♭','E','F','F♯','G','A♭','A','B♭','B'][n%12]
  pad.setAttribute('aria-label','Step '+(i+1)+' '+pad.textContent)
  pad.onclick=()=>{toggle(pad,!active(pad));render()}
  $('pads').append(pad)
  return pad
})
for(const el of [$('auto'),$('dry')])el.onclick=()=>{toggle(el,!active(el));render()}
$('grid').onchange=render
let playing=false,start=0,node=null
const channels=[new Float32Array(N),new Float32Array(N)]
function silence(){if(node){node.stop();node.disconnect();node=null}}
const monitor=createMonitor({start:listen,stop:silence,error:s=>$('msg').textContent=s})
function pos(){return ((performance.now()-start)/1000)%4}
function listen(){
  silence()
  if(!playing||!monitor.enabled)return
  const ac=monitor.context(),buffer=ac.createBuffer(2,N,48000)
  channels.forEach((v,i)=>buffer.copyToChannel(v,i))
  node=ac.createBufferSource()
  node.buffer=buffer
  node.loop=true
  node.connect(monitor.output)
  node.start(0,pos())
}
let ride=null
function setRide(on){
  toggle($('locks'),on)
  ride=on?current.fields.slice(-4,-2).map(f=>f.raw):null
}
$('locks').onclick=()=>{
  const on=!ride
  setRide(on)
  apply(false,on)
}
function render(){
  const [level,pan,room,echo,duck]=params.map(x=>+x.value)
  params.forEach(x=>x.previousSibling.value=x.value)
  const auto=active($('auto')), dry=+active($('dry')),grid=$('grid').selectedIndex
  const enabled=pads.map(active)
  let sendA=room,sendB=echo
  rack.clearRack()
  for(let base=0;base<N;base+=32){
    for(let i=0;i<32;i++){
      const n=base+i,o=i*15
      rows[o]=enabled[Math.floor(n/step)]?voice[n]:0
      rows[o+1]=+(n%24000===0)
      rows[o+2]=level
      rows[o+3]=auto?Math.max(0,Math.min(127,pan+Math.round(40*Math.sin(n*Math.PI/48000)))):pan
      if(ride && n%1000===0){
        const index=n/1000
        if(ride[0][index]<=127)sendA=ride[0][index]
        if(ride[1][index]<=127)sendB=ride[1][index]
      }
      rows[o+4]=sendB;rows[o+5]=sendA;rows[o+6]=duck
      rows[o+7]=n%96000>=72000?grid:0
      rows[o+8]=dry;rows[o+9]=5;rows[o+10]=40;rows[o+11]=52;rows[o+12]=72
    }
    rack.process()
    for(let i=0;i<32;i++)for(let c=0;c<2;c++)
      channels[c][base+i]=(rows[i*15+13+c]+kick[base+i])/49152
  }
  const ctx=document.querySelector('canvas').getContext('2d')
  ctx.clearRect(0,0,1200,160)
  let peak=0
  channels.forEach((v,c)=>{
    ctx.fillStyle=c?'#ffbb70':'#74f1cd'
    for(let i=0;i<N;i+=480){
      let m=0
      for(let j=i;j<i+480;j++)m=Math.max(m,Math.abs(v[j]))
      peak=Math.max(peak,m)
      ctx.fillRect(i/160,c?82:78,2,(c?1:-1)*Math.min(77,1+m*160))
    }
  })
  $('meter').textContent='Peak '+(20*Math.log10(peak)).toFixed(1)+' dBFS'
  listen()
}
function cursor(){
  const index=playing?Math.floor(pos()*4):-1
  pads.forEach((p,i)=>p.classList.toggle('now',index===i))
  if(playing)requestAnimationFrame(cursor)
}
$('play').onclick=()=>{if(!playing){playing=true;start=performance.now();cursor();listen()}}
$('stop').onclick=()=>{playing=false;silence();cursor()}
window.addEventListener('pagehide',$('stop').onclick)
$('reset').onclick=()=>{
  setRide(false)
  params.forEach((p,i)=>p.value=defaults[i])
  pads.forEach((p,i)=>toggle(p,rhythm[i]==='1'))
  toggle($('auto'),true);toggle($('dry'),false);$('grid').selectedIndex=0;render()
}
$('reset').onclick()
let entries=[], current, token=0
const session=$('session'),lane=$('lane'),msg=$('msg'),info=$('info')
function blank(){
  if(ride){setRide(false);render()}
  $('locks').hidden=true
  current=null
  info.textContent=''
  lane.hidden=$('apply').hidden=$('swap').hidden=true
}
function show(){
  if(ride){setRide(false);render()}
  const l=current.lanes[lane.selectedIndex]
  const related=current.fields.filter(f=>f.label.startsWith(l.label+' ')||['room?','delay?','bypass?'].includes(f.label))
  info.textContent=current.kind+' · candidate bytes from zero\n'+related.map(f=>f.label+' @'+f.offset+'   '+f.raw.join(' ')).join('\n')
  const first=current.kind==='Tracks' && lane.selectedIndex===0
  const hits=first?current.fields.slice(-4,-2).flatMap(f=>f.raw).filter(x=>x<=127).length:0
  $('locks').hidden=!hits||l.values.some(x=>x>127)
  if(first)info.textContent+='\nFirst block · '+hits+' candidate send changes'
  $('apply').disabled=$('swap').disabled=l.values.some(x=>x>127)
  if($('apply').disabled)info.textContent+='\nOutside 7-bit range. Preview unavailable.'
}
lane.onchange=show
function apply(reverse,keep=false){
  if(!keep)setRide(false)
  const values=current.lanes[lane.selectedIndex].values.slice()
  if(reverse)[values[2],values[3]]=[values[3],values[2]]
  values.forEach((v,i)=>params[i].value=v)
  toggle($('auto'),false);toggle($('dry'),false);render()
  msg.textContent=(ride?'Send ride · ':'Mix copied · ')+(reverse?'A → echo, B → room':'first send → room, second → echo')+' · Duck and Grid stay local'
}
$('apply').onclick=()=>apply(false)
$('swap').onclick=()=>apply(true)
session.onchange=async()=>{
  const id=++token
  blank()
  try{
    const e=entries[session.selectedIndex], bytes=await e.read()
    if(id!==token)return
    current=inspect(bytes,e.name)
    msg.textContent=entries.length+' available · '+current.kind
    if(!current.lanes){
      info.textContent='Unverified 7-byte groups. Try Chop or Repeat manually.\n'+current.fields.map(f=>'@'+f.offset+'   '+f.raw.join(' ')).join('\n')
      return
    }
    lane.replaceChildren(...current.lanes.map(l=>new Option(l.label)))
    lane.hidden=$('apply').hidden=false
    $('swap').hidden=current.kind!=='Rhythm'
    show()
  }catch(e){if(id===token)msg.textContent=e.message}
}
$('files').onchange=$('folder').onchange=async function(){
  const id=++token
  session.hidden=true;blank()
  const list=[],files=Array.from(this.files)
  this.value=''
  try{
    if(files.length>8192)throw Error('Too many files')
    for(const f of files){
      if(f.name.startsWith('._'))continue
      if(/\.zip$/i.test(f.name)){
        if(f.size>64*1024*1024||files.length!==1)throw Error('Choose one ZIP up to 64 MiB')
        list.push(...archive(new Uint8Array(await f.arrayBuffer())))
      }else if(/\.nc[sg]$/i.test(f.name))list.push({name:f.webkitRelativePath||f.name,read:async()=>{
        if(f.size>169092)throw Error('Oversized file')
        return new Uint8Array(await f.arrayBuffer())
      }})
    }
    if(id!==token)return
    if(!list.length||list.length>512)throw Error('Choose 1–512 .ncs or .ncg files')
    entries=list
    session.replaceChildren(...list.map(x=>new Option(x.name)))
    session.hidden=false
    await session.onchange()
  }catch(e){if(id===token)msg.textContent=e.message}
}
