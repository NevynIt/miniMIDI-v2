let banks={},revision=0
$('bank').onchange=()=>load(banks[$('bank').value])
$('file').onchange=async e=>{
 const f=e.target.files[0]
 if(!f)return
 e.target.value=''
 const ticket=++revision
 $('bank').replaceChildren()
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
  for(const name of names)$('bank').add(new Option(name,name))
  $('bank').onchange()
 }catch(err){
  if(ticket!==revision)return
  $('report').textContent=err.message
  $('slot').add(new Option('No playable preset'))
 }
}
