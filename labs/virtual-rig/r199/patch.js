let banks={},revision=0
$('bank').onchange=()=>{
 load(banks[$('bank').value])
 $('slot').disabled=!bytes
 const count=(id,label)=>$(id).length+' '+label+($(id).length===1?'':'s')
 $('progress').textContent=bytes?count('bank','bank')+' · '+count('slot','preset')+' in this bank':'Unsupported CPB bank length'
 if(!bytes)$('slot').add(new Option('Unavailable'))
}
$('file').onchange=async e=>{
 const f=e.target.files[0]
 if(!f)return
 e.target.value=''
 const ticket=++revision
 $('bank').disabled=$('slot').disabled=true
 $('progress').textContent='Loading local banks…'
 $('bank').replaceChildren(new Option('Loading…'))
 $('slot').replaceChildren()
 bytes=null
 render()
 $('report').textContent='Reading local banks…'
 try{
  if(f.size>64*1024*1024)throw Error('Choose a file up to 64 MiB.')
  const raw=new Uint8Array(await f.arrayBuffer())
  if(ticket!==revision)return
  let size=0,count=0
  if(/\.zip$/i.test(f.name)){
   banks=fflate.unzipSync(raw,{filter({name,originalSize}){
    if(++count>4096||(size+=originalSize)>128*1024*1024)throw Error('ZIP exceeds 4096 entries or 128 MiB expanded.')
    return !name.includes('__MACOSX/')&&/\.cpb$/i.test(name)&&originalSize<=3924
   }})
  }else if(/\.cpb$/i.test(f.name))banks={[f.name]:raw}
  else throw Error('Choose a Tracks CPB or ZIP.')
  const names=Object.keys(banks).sort()
  if(!names.length)throw Error('No Tracks CPB presets. Rhythm uses samples. Open Rhythm in Studio instead.')
  $('bank').replaceChildren()
  $('bank').disabled=false
  for(const name of names)$('bank').add(new Option(name,name))
  $('bank').onchange()
 }catch(err){
  if(ticket!==revision)return
  $('bank').replaceChildren(new Option('No banks loaded'))
  $('progress').textContent='Could not load presets'
  $('report').textContent=err.message
  $('slot').add(new Option('No playable preset'))
 }
}
