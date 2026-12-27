const {chromium}=require('playwright'),assert=require('node:assert/strict')
;(async()=>{
 const browser=await chromium.launch({args:['--mute-audio']})
 try{
 const page=await browser.newPage()
 const errors=[]
 page.on('pageerror',e=>{errors.push(e.message);console.log(e.message)})
 const root=process.argv[2]||'http://127.0.0.1:8105/'
 page.setDefaultTimeout(3000)
 await page.goto(root)
 await Promise.all([page.waitForURL('**/?exchange'),page.click('[href="?exchange"]')])
 const requests=[]
 page.on('request',req=>{if(/^https?:/.test(req.url())) requests.push(req.url())})
 const fs=require('fs'),x=require('./core.js')
 async function save(id){
   const event=page.waitForEvent('download')
   await page.click('#'+id)
   return new Uint8Array(fs.readFileSync(await (await event).path()))
 }
 const click=s=>page.click('#'+s),get=s=>page.textContent('#'+s)
 console.log(await page.title(),await get('stats'))
 const sound=page.locator('[data-sound]')
 assert.equal(await sound.textContent(),'Enable sound')
 await sound.click()
 await click('after')
 await page.waitForSelector('.active')
 console.log(await get('stats'))
 await sound.click()
 await click('stop')
 assert.equal(await sound.textContent(),'Enable sound')
 assert.equal(await page.getAttribute('header a','href'),'/minimidi')
 for(const src of ['Tracks','Rhythm','miniMIDI']){
  await page.selectOption('#from',src)
  for(const dst of ['Tracks','Rhythm','miniMIDI'])if(dst!==src){
   await page.selectOption('#to',dst)
   await click('after')
   await page.waitForSelector('.active');assert.match(await get('stats'),/peak [1-9]/)
   console.log(src,dst,await get('stats'))
   await click('stop')
  }
 }
 for(const src of ['Tracks','Rhythm']){
  await page.setInputFiles('#file','/tmp/minimidi-circuit/'+src+'.zip')
  await page.locator('#choice option').nth(src==='Tracks'?30:15).waitFor({state:'attached'})
  await page.selectOption('#choice',{index:await page.locator('#choice option').evaluateAll((xs,src)=>xs.findIndex(x=>x.textContent.endsWith(src==='Tracks'?'00_Bristol.ncs':'00_DN 1.ncs')),src)})
  await page.selectOption('#to','miniMIDI')
  await page.waitForSelector('#accept:enabled')
  await click('accept')
  const download=page.waitForEvent('download')
  await click('save')
  const d=await download
  const path=await d.path()
  const u=x.unpack(new Uint8Array(fs.readFileSync(path)))
  assert.deepEqual(u.files['source.zip'],new Uint8Array(fs.readFileSync('/tmp/minimidi-circuit/'+src+'.zip')))
  await page.setInputFiles('#file',{name:'copy.mmp',mimeType:'application/octet-stream',buffer:require('fs').readFileSync(path)})
  await page.locator('#choice option').filter({hasText:'copy.mmp'}).waitFor({state:'attached'})
  await page.selectOption('#to',src)
  assert.equal((await get('diff')).trim(),'0 changed bytes')
  await click('accept')
  assert.deepEqual(await save('save'),u.files['original.ncs'])
  await click('edit')
  console.log(src,await get('diff'))
  assert.match(await get('diff'),/^1 changed/)
  await click('accept')
  const returned=await save('save')
  const base=u.files['original.ncs']
  assert.equal(returned.length,base.length)
  assert.deepEqual(Array.from(returned.keys()).filter(i=>returned[i]!==base[i]),[src==='Tracks'?747:743])
  const wav=await save('bounce')
  assert.equal(Buffer.from(wav.slice(0,4)).toString(),'RIFF')
  assert(wav.slice(44).some(Boolean))
 }
 const path=require('path'),tmp=fs.mkdtempSync('/tmp/r197-browser-')
 try{
  fs.writeFileSync(tmp+'/pattern.ncs',x.fixture('Tracks'))
  fs.writeFileSync(tmp+'/data.bin','opaque')
  await page.setInputFiles('#folder',tmp)
  await page.waitForSelector('#accept:enabled')
  await page.selectOption('#to','Rhythm')
  const template=x.fixture('Rhythm')
  await page.setInputFiles('#base',{name:'session.ncs',mimeType:'application/octet-stream',buffer:Buffer.from(template)})
  await page.getByText(/Local template/).waitFor()
  await click('accept')
  assert.deepEqual(await save('save'),x.convert(x.parse(x.fixture('Tracks')),template).b)
  await page.setInputFiles('#file',tmp+'/data.bin')
  await page.locator('#warn').filter({hasText:'damaged'}).waitFor()
  assert(await page.isDisabled('#save'))
 }finally{fs.rmSync(tmp,{recursive:true})}
 console.log('Folder, destination template, malformed input, render, exact original ZIP and return edits verified')
 assert.deepEqual(requests,[])
 assert.deepEqual(errors,[])
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
