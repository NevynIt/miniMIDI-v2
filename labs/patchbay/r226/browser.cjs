const {chromium}=require('playwright'),assert=require('node:assert/strict')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output']})
 try{
 const root=process.argv[2]
 const p=await b.newPage({offline:!root})
 p.setDefaultTimeout(4500)
 const errs=[]
 p.on('pageerror',e=>{errs.push(e.message);console.error(e.message)})
 await p.addInitScript(()=>{window.AudioContext=class extends AudioContext{
   constructor(opts){super({...opts,sinkId:{type:'none'}})}
 }})
 if(root){
   await p.goto(root)
   await p.click('a[href="./r226/"]')
 }else await p.goto(require('url').pathToFileURL(process.cwd()+'/index.html').href)
 for(const width of [1280,390]){
   await p.setViewportSize({width,height:820})
   assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 }
 assert(await p.evaluate(()=>!playing&&!node&&!monitor.enabled))
 assert.equal(await p.textContent('#clips'),'0 clipped samples')
 await p.click('#dry')
 const levels=await p.locator('#levels b').allTextContents()
 assert.equal(+levels[2],0);assert(+levels[3]>0&&+levels[4]>0)
 await p.click('#wet')
 assert.equal(await p.locator('#levels b').nth(3).textContent(),'0')
 await p.click('#reset')
 await p.click('#stack')
 assert.equal(await p.textContent('#clips'),'92670 clipped samples')
 assert(await p.evaluate(()=>!playing&&!node))
 await p.click('#stop')
 await p.focus('#pan');await p.keyboard.press('End')
 assert.equal(await p.locator('#levels b').nth(2).textContent(),'0')
 await p.click('#play')
 assert(await p.evaluate(()=>playing&&!node))
 await p.click('[data-sound]')
 await p.waitForFunction(()=>node&&monitor.enabled)
 await p.click('[data-sound]')
 assert(await p.evaluate(()=>playing&&!node&&localStorage['minimidi.sound']==='off'))
 await p.click('#stop')
 await p.click('[data-sound]');await p.reload()
 assert(await p.evaluate(()=>!node&&!playing&&localStorage['minimidi.sound']==='on'))
 await p.click('#play');await p.waitForFunction(()=>node!==null)
 await p.click('#stack')
 assert(await p.evaluate(()=>!playing&&!node))
 await p.click('#stop')
 await p.click('[data-sound]')
 await p.focus('#block');await p.keyboard.press('End')
 assert.match(await p.textContent('#frame'),/191968/)
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 if(root){
   await p.route('**/minimidi',r=>r.fulfill({body:'menu'}))
   await p.focus('header a');await p.keyboard.press('Enter');await p.waitForURL('**/minimidi')
 }
 assert.deepEqual(errs,[])
 console.log('PASS',root||'offline','silent Chromium 1280/390, meters',levels,'mute, pan, 92670 clips, scrub, opt-in, restore, stop and menu')
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
