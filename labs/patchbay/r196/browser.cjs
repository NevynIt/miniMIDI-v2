const {chromium}=require('playwright'),assert=require('node:assert/strict')
const fs=require('fs'),path=require('path')
const root=process.argv[2],zips=process.argv[3]||'/tmp/minimidi-circuit'
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-background-networking']})
 const dir=fs.mkdtempSync(path.join(require('os').tmpdir(),'nightbus-'))
 try{
 const p=await b.newPage({offline:!root})
 p.setDefaultTimeout(4000)
 const errors=[]
 p.on('pageerror',e=>{errors.push(e.message);console.error(e.message)})
 await p.addInitScript(()=>{window.AudioContext=class extends AudioContext{
   constructor(options){super({...options,sinkId:{type:'none'}})}
 }})
 if(root){
   await p.goto(root)
   await p.click('a[href="./r196/"]')
 }else await p.goto(require('url').pathToFileURL(path.resolve('index.html')).href)
 for(const width of [1280,390]){
   await p.setViewportSize({width,height:830})
   assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 }
 assert(await p.evaluate(()=>!playing&&!node&&!monitor.enabled))
 await p.click('#play')
 assert(await p.evaluate(()=>playing&&!node))
 await p.click('[data-sound]')
 await p.waitForFunction(()=>node&&monitor.enabled)
 assert.equal(await p.textContent('[data-sound]'),'Mute sound')
 const before=await p.evaluate(()=>channels[0].slice(0,2000).join())
 await p.click('#dry')
 assert.notEqual(before,await p.evaluate(()=>channels[0].slice(0,2000).join()))
 await p.click('[data-sound]')
 assert(await p.evaluate(()=>!node&&playing&&localStorage['minimidi.sound']==='off'))
 await p.click('#stop')
 await p.click('[data-sound]')
 await p.reload()
 assert(await p.evaluate(()=>!node&&!playing&&localStorage['minimidi.sound']==='on'))
 await p.click('#play')
 await p.waitForFunction(()=>node!==null)
 await p.click('#stop')
 assert(await p.evaluate(()=>!node&&!playing))
 await p.click('[data-sound]')
 await p.click('#pads button')
 await p.selectOption('#grid',{label:'Repeat'})
 for(const [name,count] of [['Tracks',31],['Rhythm',17]]){
   await p.setInputFiles('#files',path.join(zips,name+'.zip'))
   await p.waitForFunction(n=>session.options.length===n&&current!==null,count)
   let rides=0
   for(let i=0;i<count;i++){
     await p.selectOption('#session',{index:i})
     await p.waitForFunction(()=>current!==null)
     if(await p.isVisible('#apply'))await p.click('#apply')
     if(await p.isVisible('#locks')){
       await p.click('#locks')
       assert(await p.evaluate(()=>ride.length===2))
       rides++
     }
   }
   assert.equal(rides,name==="Tracks"?5:0)
   console.log(name,count,'ZIP entries inspected')
 }
 for(const name of ['pier.ncs','city.ncs','tiles.ncg']){
   fs.copyFileSync(name,path.join(dir,name))
   await p.setInputFiles('#files',name)
   await p.waitForFunction(n=>session.value===n&&current!==null,name)
   if(name==='pier.ncs'){
     await p.click('#swap')
     assert.deepEqual(await p.evaluate(()=>params.map(x=>+x.value).slice(0,4)),[80,64,90,40])
   }
 }
 await p.setInputFiles('#folder',dir)
 await p.waitForFunction(()=>session.options.length===3&&current!==null)
 await p.setInputFiles('#files',{name:'bad.ncs',mimeType:'application/octet-stream',buffer:Buffer.alloc(10)})
 await p.waitForFunction(()=>msg.textContent.includes('Unfamiliar'))
 assert(await p.isHidden('#apply'))
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 if(root){
   await p.route('**/minimidi',route=>route.fulfill({body:'menu'}))
   await p.focus('header a');await p.keyboard.press('Enter')
   await p.waitForURL('**/minimidi')
 }
 assert.deepEqual(errors,[])
 console.log('PASS',root||'file','desktop/mobile, silent sink, mute, restore, stop, bypass, file/folder/ZIP, malformed, menu')
 }finally{await b.close();fs.rmSync(dir,{recursive:true})}
})().catch(e=>{console.error(e);process.exitCode=1})
