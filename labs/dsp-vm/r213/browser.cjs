const {chromium}=require('playwright'),assert=require('assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 for(const width of [360,1280]){
 const p=await b.newPage({viewport:{width,height:800}})
 await p.goto(process.argv[2]+'/demos.html')
 await p.click('a[href="pulse213.html"]')
 await p.selectOption('#cpu','cortex-m33')
 assert((await p.textContent('#sizes')).includes('264 B'))
 assert.equal(await p.locator('tr').count(),6)
 await p.focus('#cursor');await p.keyboard.press('ArrowLeft')
 assert((await p.textContent('#value')).includes('Frame 63'))
 await p.click('#replay')
 assert.equal(await p.textContent('#result'),'128 / 128 exact')
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 console.log(width,'passed')
 }
 }finally{await b.close()}
})()
