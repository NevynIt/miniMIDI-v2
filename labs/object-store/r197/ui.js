const $=id=>document.getElementById(id), warn=s=>$('warn').textContent=s
let ctx,source,timer,epoch=0,loadID=0,files={},entries=[],phrase,target,result,output,name,edited=false,loaded=false
function stop(){
  epoch++
  source?.stop();source=null;clearInterval(timer)
  $('grid').querySelectorAll('button').forEach(b=>b.classList.remove('active'))
}
const monitor=soundToggle({start:s=>ctx=s,stop:()=>{ctx=null;source=null},warn,hide:true})
$('stop').onclick=stop
async function play(p){
  stop()
  const id=epoch
  try{
    await monitor.ready
    if(id!==epoch)return
    const {pcm,peak,unit}=render(p)
    $('stats').textContent=p.notes.length+' notes · '+p.bpm+' BPM · digital peak '+peak
    if(monitor.enabled&&ctx?.current()){
      const c=ctx.context,b=c.createBuffer(2,pcm.length/2,48000)
      for(let j=0;j<2;j++)for(let i=0,a=b.getChannelData(j);i<a.length;i++)a[i]=pcm[2*i+j]/65536
      source=c.createBufferSource();source.buffer=b;source.connect(ctx.output);source.start()
    }
    const start=performance.now()
    timer=setInterval(()=>{
      const i=Math.floor((performance.now()-start)*48/unit)
      Array.from($('grid').children).forEach((el,k)=>el.classList.toggle('active',k===i))
      if(i>=p.steps)clearInterval(timer)
    },24)
  }catch(e){warn(e.message)}
}
function clear(){
  stop();output=result=null
  $('accept').checked=false
  for(const key of ['save','bounce','accept','before','after','edit','undo','original'])$(key).disabled=true
  for(const key of ['diff','loss','grid','stats','warn'])$(key).textContent=''
}
function preview(){
  clear()
  if(!phrase)return
  try{
    const to=$('to').value
    check(to!==$('from').value,'Choose a different destination.')
    const p=structuredClone(phrase)
    if(edited&&p.notes.length)p.notes[0][3]=p.notes[0][3]===48?96:48
    const original=files['original.ncs']
    const returning=original&&model(original)===to&&!target
    let diff=[],info=''
    if(to==='miniMIDI'){
      result=p;output=bundle(p,files);unpack(output)
      check(output.length<=64*1024**2,'MMP1 exceeds the 64 MiB reload limit')
      name='Crossing.mmp'
      info='MMP1 stores the phrase and exact supplied source bytes. Folder files are archived by relative name. Standalone NCS has no samples.'
    }else{
      const base=target||(returning?original:fixture(to))
      check(model(base)===to,'Select a matching destination template.')
      if(returning){
        const prior=parse(base)
        check(prior.steps===p.steps&&prior.bpm===p.bpm&&prior.notes.length===p.notes.length,'Incompatible return')
        output=base.slice()
        let k=0
        for(let i=0;i<p.steps;i++){
          const tr=to==='Tracks',o=740+i*(tr?28:8)
          for(let j=0;j<6;j++){
            const a=tr?o+7+4*j:o+3
            if((base[o+(tr?0:2)]&(1<<j))&&base[a]){
              const n=p.notes[k],v=n[3]
              check(n.every((x,l)=>l===3||x===prior.notes[k][l]),'Only velocity return supported')
              if(output[a]!==v)diff.push([a,output[a],v])
              output[a]=v;k++
            }
          }
        }
        result=parse(output)
        check(JSON.stringify(result.notes)===JSON.stringify(p.notes),'Shared Rhythm repeat velocity. Use another template.')
        info='Return to the stored original. Only changed velocity bytes may differ.'
      }else{
        const plan=convert(p,base)
        output=plan.b;diff=plan.diff;result=plan.changed
        info=(target?'Local template.':'Synthetic layout probe only. Supply a destination NCS for real data.')+
          ' Replace '+plan.prior+' template events and global tempo. Drop '+plan.dropped+' events. Rhythm keeps one hit per step. Destination probability, sample flips, patches and mix remain.'
      }
      name=(!target&&!returning?'Probe':'Exchange')+'.ncs'
      info+=' Only a session is exported. Keep the original Pack and its samples separately.'
    }
    $('loss').textContent=info+' First lane only. No other patterns, sample assignment, automation, routing, sidechain, Grid FX or effects transfer in the playable phrase. Tines substitutes for all sounds. Rhythm pitch and timing are provisional.'
    $('diff').textContent=to==='miniMIDI'?output.length+' bytes · '+Object.keys(files).join(', '):diff.length+' changed bytes\n'+diff.map(x=>x.join('   ')).join('\n')
    $('stats').textContent=p.notes.length+' → '+result.notes.length+' notes · '+p.bpm+' BPM · '+name
    for(let i=0;i<result.steps;i++){
      const n=result.notes.filter(x=>x[0]===i),b=document.createElement('button')
      b.disabled=!n.length;b.textContent=n.length?n[0][2]+(n.length>1?'+':''):'·'
      if(n.length)b.className='hit'
      b.title='Step '+(i+1)+' · '+n.map(x=>'note '+x[2]+' velocity '+x[3]).join(', ')
      b.onclick=()=>play({...result,steps:1,notes:n.map(x=>[0,...x.slice(1)])})
      $('grid').append(b)
    }
    $('before').disabled=$('after').disabled=$('edit').disabled=!p.notes.length
    $('undo').disabled=!edited
    $('accept').disabled=false
    $('original').disabled=!original
    if(p.projection)warn('Level envelope only. Original render remains in the MMP1.')
    if(!p.notes.length)warn('Silent first lane. Choose another session.')
  }catch(e){clear();warn(e.message)}
}
function download(bytes,filename){
  const a=document.createElement('a')
  a.href=URL.createObjectURL(new Blob([bytes]));a.download=filename;a.click()
  setTimeout(()=>URL.revokeObjectURL(a.href),30000)
}
$('original').onclick=()=>download(files['source.zip']||files['original.ncs'],files['source.zip']?'Original.zip':'Original.ncs')
$('accept').onchange=()=>$('bounce').disabled=$('save').disabled=!$('accept').checked
$('save').onclick=()=>{if(output&&$('accept').checked)download(output,name)}
$('before').onclick=()=>play(phrase)
$('after').onclick=()=>play(result)
$('edit').onclick=()=>{edited=!edited;preview()}
$('undo').onclick=()=>{edited=false;preview()}
function setModel(m){
  $('from').value=m
  if($('to').value===m)$('to').value=m==='miniMIDI'?'Tracks':'miniMIDI'
}
function reset(){
  loadID++;target=null;edited=false;files={};entries=[]
  for(const key of ['file','folder','base'])$(key).value=''
  $('choice').replaceChildren(new Option('Night Crossing · synthetic'))
  const m=$('from').value
  setModel(m)
  if(m==='miniMIDI')phrase=demo()
  else{
    files['original.ncs']=fixture(m)
    phrase=parse(files['original.ncs'])
  }
  preview()
}
$('from').onchange=$('reset').onclick=reset
$('to').onchange=()=>{target=null;$('base').value='';preview()}
async function select(){
  if(!entries.length)return
  const id=++loadID
  clear();phrase=null;edited=false
  try{
    const e=entries[$('choice').selectedIndex],b=await e.read()
    if(id!==loadID)return
    const p=parse(b)
    files['original.ncs']=b;files['path.txt']=enc(e.name)
    phrase=p;setModel(model(b));preview()
  }catch(e){if(id===loadID)warn(e.message)}
}
$('choice').onchange=select
async function openLocal(input){
  const id=++loadID
  clear()
  const template=input.id==='base'
  if(!template){
    target=null;files={};phrase=null;entries=[];edited=false
    $('base').value='';$('choice').replaceChildren()
  }
  try{
    const list=Array.from(input.files)
    check(list.length&&list.length<=8192&&list.reduce((s,f)=>s+f.size,0)<=64*1024**2,'Limit 64 MiB / 8192 entries')
    const f=list[0],folder=input.id==='folder'
    const b=folder?null:new Uint8Array(await f.arrayBuffer())
    if(id!==loadID)return
    if(template){
      check(phrase,'Open a source first')
      parse(b);target=b;preview();return
    }
    if(!folder&&/\.mmp$/i.test(f.name)){
      const u=unpack(b)
      files=u.files;phrase=u.phrase
      setModel('miniMIDI');$('choice').add(new Option(f.name));preview();return
    }
    if(folder){
      const tree=Object.create(null)
      for(const file of list){
        const path=file.webkitRelativePath
        check(!Object.hasOwn(tree,path)&&!path.split('/').some(s=>['.','..','__proto__','constructor','prototype',''].includes(s)))
        tree[path]=new Uint8Array(await file.arrayBuffer())
      }
      if(id!==loadID)return
      files['source.zip']=fflate.zipSync(tree,{level:0})
    }else if(/\.zip$/i.test(f.name))files['source.zip']=b
    entries=files['source.zip']?archive(files['source.zip']).filter(e=>/\.ncs$/i.test(e.name)&&!e.name.split('/').includes('__MACOSX')):[{name:f.name,read:async()=>b}]
    check(entries.length,'No NCS found')
    for(const e of entries)$('choice').add(new Option(e.name))
    await select()
  }catch(e){if(id===loadID){if(template){target=null;phrase=null}warn(e.message)}}
}
for(const key of ['file','folder','base'])$(key).onchange=e=>openLocal(e.target)
reset()
$('bounce').onclick=()=>{
  if(!result||!$('accept').checked)return
  const p=structuredClone(phrase)
  if(edited&&p.notes.length)p.notes[0][3]=p.notes[0][3]===48?96:48
  const {pcm}=render(p)
  const b=new Uint8Array(44+pcm.length),v=new DataView(b.buffer)
  b.set(enc('RIFF'));b.set(enc('WAVEfmt '),8);b.set(enc('data'),36)
  for(const [off,n] of [[4,b.length-8],[16,16],[20,65537],[24,48000],[28,96000],[32,1048578],[40,pcm.length]])v.setUint32(off,n,true)
  for(let i=0;i<pcm.length;i+=2)v.setInt16(44+i,(pcm[i]+pcm[i+1])/2,true)
  download(b,'Tines.wav')
}
