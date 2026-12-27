const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const fs=require('node:fs')
const zip=require('../R191/fflate.js')
const source='/tmp/minimidi-circuit/'
const dir=fs.mkdtempSync('/tmp/import-')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-input','--disable-audio-output']})
 try{
 const p=await b.newPage({viewport:{width:375,height:800}})
 await p.addInitScript(()=>{window.AudioContext=class extends AudioContext{constructor(){super({sinkId:{type:'none'}})}}})
 p.setDefaultTimeout(6000)
 const errors=[]
 p.on('pageerror',e=>errors.push(e.message))
 const files=zip.unzipSync(fs.readFileSync(source+'Tracks.zip'))
 for(const ext of ['cpb','ncs']){
  const name=Object.keys(files).sort().find(n=>n.startsWith('Tracks/')&&n.endsWith('.'+ext))
  fs.writeFileSync(dir+'/test.'+ext,files[name])
 }
 async function pick(path,selector='label:has(#file)'){
  const wait=p.waitForEvent('filechooser')
  await p.click(selector)
  await (await wait).setFiles(path)
 }
 for(const page of ['r191/','r199/','r199/patch.html']){
  await p.goto('http://127.0.0.1:8106/minimidi/virtual-rig/'+page)
  assert.equal(await p.getAttribute('header a','href'),'/minimidi')
  assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
  const patch=page.endsWith('html')
  if(page==='r199/')assert.equal(await p.locator('nav a span').count(),8)
  const status=patch?'#progress':'#importState'
  await p.evaluate(id=>{
   window.changes=[]
   const element=document.querySelector(id)
   new MutationObserver(()=>changes.push(element.textContent)).observe(element,{childList:true})
  },status)
  for(const [path,expected] of [
   [source+'Tracks.zip',patch?'32 banks':'31 projects · 32 preset banks'],
   [source+'Rhythm.zip',patch?'Could not load presets':'16 projects · 0 preset banks'],
   [dir+'/test.cpb',patch?'1 bank':'0 projects · 1 preset bank'],
   ...patch?[]:[[dir+'/test.ncs','1 project · 0 preset banks'],[dir,'1 project · 1 preset bank']]
  ]){
   await pick(path,path===dir?'label:has(#folder)':patch?'#file':undefined)
   await p.locator(status).filter({hasText:expected}).waitFor()
   console.log(page,path.split('/').pop(),await p.innerText(status))
  }
  await pick({name:'bad.zip',buffer:Buffer.from('bad'),mimeType:'application/zip'},patch?'#file':undefined)
  await p.locator(status).filter({hasText:'Could not'}).waitFor()
  assert(await p.isDisabled(patch?'#slot':'#choice'))
  assert(await p.evaluate(()=>changes.some(v=>v.includes('Loading'))))
 }
 assert.deepEqual(errors,[])
 }finally{await b.close();fs.rmSync(dir,{recursive:true,force:true})}
})()
