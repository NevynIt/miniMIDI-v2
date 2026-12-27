const {chromium}=require('playwright'),assert=require('node:assert/strict'),fs=require('fs')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output']})
 try{
 const root=process.argv[2]
 const p=await b.newPage({offline:!root})
 p.setDefaultTimeout(4500)
 const errs=[]
 p.on('pageerror',e=>errs.push(e.message))
 if(root){
   await p.goto(root)
   await p.click('a[href="./r223/"]')
 }else await p.goto(require('url').pathToFileURL(process.cwd()+'/index.html').href)
 assert.equal(await p.evaluate(()=>rows.join('\n')+'\n'),fs.readFileSync('golden.csv','utf8'))
 for(const width of [1280,390]){
   await p.setViewportSize({width,height:820})
   assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
   for(let i=0;i<3;i++){
     await p.locator('nav button').nth(i).click()
     await p.locator('input').focus()
     await p.keyboard.press('Home')
     for(let j=0;j<7;j++){
       if(j)await p.keyboard.press('ArrowRight')
       const side=i===0?j>=2:i===1?j>2:false
       assert.equal(await p.textContent('#rev'),'Revision '+(side?2:1))
       assert.match(await p.textContent('.live'),side?/Guest B/:/Guest A/)
     }
     assert.equal(await p.textContent('article:first-child span'),['Held · A3 C4 E4','Held · A3 C4 E4 C5','Held · A4'][i])
   }
 }
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 if(root){
   await p.route('**/minimidi',r=>r.fulfill({body:'menu'}))
   await p.focus('header a');await p.keyboard.press('Enter');await p.waitForURL('**/minimidi')
 }
 assert.deepEqual(errs,[])
 console.log('PASS',root||'offline','muted Chromium, 21 golden rows, 1280/390, 3 modes, keyboard and Labs link')
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
