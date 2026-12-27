import {soundToggle} from './sound.js'
const $=id=>document.getElementById(id)
const warn=m=>$('status').textContent=m
const check=(ok,message='Unfamiliar layout. Original preserved.')=>{if(!ok)throw Error(message)}
const sha=async data=>Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',data)),
  b=>b.toString(16).padStart(2,'0')).join('')
const [module,proof]=await Promise.all([
  fetch('player.wasm').then(r=>r.arrayBuffer()).then(b=>WebAssembly.compile(b)),
  fetch('proof.json').then(r=>r.json())
])
let link,source,timer,input,files,archive,plan,pattern,edited,version=0
let generation=0
function silence(){
  generation++
  source?.stop()
  source=null
  clearInterval(timer)
  $('grid').querySelectorAll('.active').forEach(el=>el.classList.remove('active'))
}
function stop(){
  silence()
  if(input)input.onmidimessage=null
  input=null
  $('port').selectedIndex=0
}
const sound=soundToggle({start:s=>link=s,stop,warn,hide:true})
$('stop').onclick=stop
$('midi').onclick=async()=>{
  stop()
  try{
    const access=await navigator.requestMIDIAccess({sysex:false})
    const ports=[...access.inputs.values()]
    $('port').replaceChildren(new Option('Disconnected'),...ports.map(p=>new Option(p.name)))
    warn(ports.length?'Choose an input.':'No MIDI inputs. Tap a pad instead.')
    $('port').onchange=()=>{
      const next=ports[$('port').selectedIndex-1]
      if(input)input.onmidimessage=null
      input=next
      if(input)input.onmidimessage=({data:[s,p,v]})=>{
        if((s&240)===144 && v) play({steps:1,bpm:100,notes:[[0,0,p,v,5]]})
      }
    }
  }catch{warn('MIDI unavailable. Tap a pad instead.')}
}

function render({steps,bpm,notes}){
  const x=new WebAssembly.Instance(module).exports
  x._initialize()
  check(x.openProject(0)&&x.command(0,1),'Player start failed')
  const ticket=x.connectPort(101)
  const unit=48000*15/bpm
  const queue=[]
  for(const [step,tick,pitch,velocity,gate] of notes){
    const t=Math.round((step+tick/6)*unit)
    queue.push([t,144,pitch,velocity],[Math.min(Math.round(steps*unit),
      t+Math.round(Math.max(1,gate)*unit/6)),128,pitch,0])
  }
  queue.sort((a,b)=>a[0]-b[0]||a[1]-b[1])
  const pcm=new Int16Array(2*(Math.ceil(steps*unit)+12000))
  const mem=new Int16Array(x.memory.buffer)
  let peak=0,pos=0,k=0
  while(pos<pcm.length/2){
    while(queue[k]?.[0]===pos){
      const [,s,n,v]=queue[k++]
      check(x.midi(101,ticket,s,n,v),'Player rejected event')
    }
    const count=Math.min(32,pcm.length/2-pos,(queue[k]?.[0]??Infinity)-pos)
    const at=x.renderBlock(count)/2
    for(let i=0;i<2*count;i++){
      const sample=mem[at+i]
      pcm[pos*2+i]=sample
      peak=Math.max(peak,Math.abs(sample))
    }
    pos+=count
  }
  return {pcm,peak,unit}
}
async function play(p){
  silence()
  try{
    const token=generation
    if(sound.enabled && sound.ready)await sound.ready
    if(token!==generation)return
    const start=performance.now()
    const {pcm,peak,unit}=render(p)
    const elapsed=performance.now()-start
    const stats=$('stats')
    stats.textContent=p.notes.length+' notes · peak '+peak+' · '+(pcm.length/96000).toFixed(2)+' s · rendered in '+elapsed.toFixed(1)+' ms'
    stats.dataset.peak=peak
    stats.dataset.ms=elapsed
    stats.dataset.hash=''
    if(crypto.subtle)sha(pcm).then(h=>{if(token===generation)stats.dataset.hash=h})
    if(sound.enabled && link?.current()){
      const c=link.context,b=c.createBuffer(2,pcm.length/2,48000)
      for(let j=0;j<2;j++){
        const lane=b.getChannelData(j)
        for(let i=0;i<lane.length;i++)lane[i]=pcm[i*2+j]/65536
      }
      source=c.createBufferSource()
      source.buffer=b
      source.connect(link.output)
      source.start()
    }
    if(p===pattern||p===edited){
      const begin=performance.now()
      timer=setInterval(()=>{
        const step=Math.floor((performance.now()-begin)*48/unit)
        Array.from($('grid').children).forEach((el,i)=>el.classList.toggle('active',step===i))
        if(step>=p.steps)clearInterval(timer)
      },25)
    }
  }catch(e){warn(e.message)}
}
$('play').onclick=()=>play(pattern)
$('edit').onclick=()=>play(edited)
function show(p,after){
  pattern=p
  edited=after
  $('play').disabled=!p?.notes.length
  $('edit').disabled=!after
  $('grid').replaceChildren()
  if(!p)return
  $('title').textContent=p.label+' · '+p.bpm+' BPM · '+p.steps+' steps'
  for(let i=0;i<p.steps;i++){
    const hits=p.notes.filter(n=>n[0]===i)
    const el=document.createElement('button')
    el.textContent=hits.length?hits[0][2]+(hits.length>1?'+':''):'·'
    el.title='Step '+(i+1)+' · '+(hits.map(n=>'note '+n[2]+' velocity '+n[3]).join(', ')||'rest')
    el.setAttribute('aria-label',el.title)
    el.disabled=!hits.length
    if(hits.length)el.className='hit'
    el.onclick=()=>play({...p,steps:1,notes:hits.map(n=>[0,...n.slice(1)])})
    $('grid').append(el)
  }
  if(!p.notes.length)warn('No active notes in this lane. Choose another session.')
}
function reset(){
  stop()
  warn('')
  plan=null
  $('save').disabled=true
  $('title').textContent=$('stats').textContent=$('info').textContent=''
  show(null)
  return ++version
}
function demo(){
  $('importState').textContent='Built-in example'
  $('choice').disabled=false
  reset()
  archive=files=null
  $('choice').replaceChildren(new Option('Glass stairs · original example'))
  const p={label:'Glass stairs',bpm:112,steps:16,notes:
    [60,0,67,72,0,76,0,67,62,0,69,74,0,79,76,0].flatMap((n,i)=>n?[[i,0,n,110-i*2,5]]:[])}
  const a=structuredClone(p)
  a.notes[0][2]=64
  show(p,a)
  $('info').textContent='First note 60 → 64. Numbers show MIDI pitch. A plus marks multiple events.'
}
$('demo').onclick=demo
demo()

function parse(b){
  const magic=String.fromCharCode(...b.slice(0,4))
  const tr=magic==='USER'
  check((tr?b.length===160780:magic==='RUSE'&&b.length===169092)
    && new DataView(b.buffer,b.byteOffset).getUint32(4,true)===b.length)
  const base=740,settings=base+(tr?896:256)
  const [end,start,rate,dir]=b.slice(settings,settings+4)
  check(end<32 && !start && rate===3 && !dir && b[52]>=40 && b[52]<=240,
    'Only forward patterns from step 1 at standard rate are supported.')
  const notes=[]
  for(let i=0;i<=end;i++){
    const o=base+i*(tr?28:8)
    const mask=b[o+(tr?0:2)]
    check(mask<=63)
    for(let j=0;j<6;j++)if(mask&(1<<j)){
      const a=tr?o+4+4*j:o
      const pitch=b[a],gate=b[a+1]&127,tick=tr?b[a+2]:j,v=b[a+3]
      check(pitch<=127&&v<=127&&tick<6&&gate<=96)
      if(v)notes.push([i,tick,pitch,v,gate])
    }
  }
  return {label:tr?'Tracks · Synth 1':'Rhythm · block 0',steps:end+1,bpm:b[52],notes}
}
async function choose(){
  const rev=reset()
  try{
    const path=$('choice').value
    const b=files[path]
    const digest=crypto.subtle?await sha(b):'unavailable on HTTP'
    if(rev!==version)return
    const r=proof[digest]
    const bank=/\.cpb$/i.test(path)
    if(bank){
      check(b.length%512===340&&b.length<=3924)
      $('title').textContent='Patch bank · raw cutoff candidates by slot'
      $('stats').textContent=Array.from({length:Math.ceil(b.length/512)},(_,i)=>b[i*512+64]).join(' · ')
    }
    const p=bank?null:parse(b)
    const info=$('info')
    info.textContent=b.length+' bytes · SHA-256 '+digest
    if(!r){
      show(p)
      info.textContent+='\nRead only · no verified edit for these bytes.'
      return
    }
    const changed=b.slice()
    check(b[r.offset]===r.before)
    changed[r.offset]=r.after
    check(await sha(changed)===r.result)
    if(rev!==version)return
    show(p,bank?null:parse(changed))
    const whole=archive===r.archive && path===r.path
    plan={changed,path,whole}
    info.textContent+='\n'+r.field+' · byte '+r.offset+' (zero based) · '+r.before+' → '+r.after+'\nNew SHA-256 '+r.result
    $('save').textContent=whole?'Save new Pack ZIP':'Save edited file only'
    $('save').disabled=false
  }catch(e){warn(e.message)}
}
$('choice').onchange=()=>{if(files)choose()}
const relevant=n=>!n.includes('__MACOSX/')&&/\.(ncs|cpb)$/i.test(n)
function unpack(raw,whole){
  let total=0
  const names=new Set()
  return fflate.unzipSync(raw,{filter({name,originalSize}){
    total+=originalSize
    check(total<=128*1024*1024&&names.size<4096,'Archive exceeds limits')
    check(!names.has(name)&&!name.startsWith('/')&&!/[\\:\0]/.test(name)
      && !name.split('/').some(s=>['..','.','__proto__','constructor','prototype'].includes(s)),
      'Unsafe or duplicate ZIP path')
    names.add(name)
    return whole||relevant(name)
  }})
}
async function open(e){
  const rev=reset()
  const list=Array.from(e.target.files)
  e.target.value=''
  const picker=$('choice'), state=$('importState')
  picker.disabled=true
  picker.replaceChildren(new Option('Loading…'))
  state.textContent='Loading projects and banks…'
  files=archive=null
  try{
    if(e.target.id==='file')check(list.length===1 && /[.](zip|ncs|cpb)$/i.test(list[0].name),'Choose one ZIP, NCS project or Tracks CPB bank.')
    check(list.length<=4096&&list.reduce((s,f)=>s+f.size,0)<=64*1024*1024,'Input exceeds limits')
    let items=Object.create(null),pin=null
    if(list.length===1&&/\.zip$/i.test(list[0].name)){
      const raw=new Uint8Array(await list[0].arrayBuffer())
      pin=crypto.subtle?await sha(raw):null
      items=unpack(raw,Object.values(proof).some(r=>r.archive===pin))
    }else{
      for(const f of list)if(relevant(f.name))items[f.webkitRelativePath||f.name]=new Uint8Array(await f.arrayBuffer())
    }
    const paths=Object.keys(items).filter(relevant).sort((a,b)=>Number(/\.cpb$/i.test(a))-Number(/\.cpb$/i.test(b))||a.localeCompare(b))
    check(paths.length,'No NCS sessions or CPB banks found.')
    if(rev!==version)return
    files=items
    archive=pin
    const projects=paths.filter(n=>/[.]ncs$/i.test(n)).length
    state.textContent=projects+' project'+(projects===1?'':'s')+' · '+(paths.length-projects)+' preset bank'+(paths.length-projects===1?'':'s')
    picker.replaceChildren(...paths.map(n=>new Option((/[.]ncs$/i.test(n)?'Project · ':'Bank · ')+n,n)))
    picker.disabled=false
    await choose()
  }catch(err){
    if(rev!==version)return
    state.textContent='Could not open selection'
    picker.replaceChildren(new Option('No files loaded'))
    warn(err.message)
  }
}
$('file').onchange=$('folder').onchange=open
$('save').onclick=()=>{
  try{
    const {path,changed,whole}=plan
    let bytes=changed
    if(whole){
      const next={...files,[path]:changed}
      bytes=fflate.zipSync(next,{level:0})
      const back=unpack(bytes,true)
      check(Object.keys(back).length===Object.keys(next).length)
      for(const [name,b] of Object.entries(next)){
        const read=back[name]
        check(read?.length===b.length&&b.every((v,i)=>v===read[i]),'ZIP verification failed')
      }
    }
    const a=document.createElement('a')
    a.href=URL.createObjectURL(new Blob([bytes]))
    a.download=whole?'Circuit-copy.zip':'copy-'+path.split('/').pop()
    a.click()
    setTimeout(()=>URL.revokeObjectURL(a.href),60000)
  }catch(e){warn(e.message)}
}
