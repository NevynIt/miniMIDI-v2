const {chromium}=require('playwright'),assert=require('assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox','--disable-audio-output']})
 try{
 for(const width of [360,1280]){
 const p=await b.newPage({viewport:{width,height:820}})
 p.setDefaultTimeout(4000)
 p.on('pageerror',console.error)
 await p.goto((process.argv[2]||'http://172.28.0.2:8101/')+'demos.html')
 await p.click('a[href="fm245.html"]')
 await p.waitForSelector('#knobs input')
 assert(await p.isDisabled('#play'))
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert((await p.textContent('#trace')).includes('4 voices · level 2048'))
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 await p.click('#sound');await p.click('#play');await p.click('#sound')
 assert(await p.isDisabled('#play'))
 const before=await p.evaluate(()=>document.querySelector('canvas').toDataURL())
 await p.selectOption('#graph','1')
 assert((await p.textContent('#counts')).includes('31744'))
 assert(before!==await p.evaluate(()=>document.querySelector('canvas').toDataURL()))
 await p.selectOption('#graph','2')
 await p.fill('#feedback','100')
 await p.fill('#block','1113')
 assert((await p.textContent('#trace')).includes('0 voices · level 0'))
 console.log(width,p.url(),await p.textContent('#trace'))
 }
 }finally{await b.close()}
})()
