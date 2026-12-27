const {chromium}=require('playwright'),assert=require('assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox','--disable-audio-output']})
 try{
 for(const width of [360,1280]){
 const p=await b.newPage({viewport:{width,height:820}})
 p.setDefaultTimeout(4000)
 p.on('pageerror',console.error)
 await p.goto((process.argv[2]||'http://172.28.0.2:8101/')+'demos.html')
 await p.click('a[href="motion227.html"]')
 await p.waitForSelector('#knobs input')
 assert(await p.isDisabled('#play'))
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert((await p.textContent('#trace')).includes('gate 1'))
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 await p.click('#sound');await p.click('#play');await p.click('#sound')
 assert(await p.isDisabled('#play'))
 const phase=await p.textContent('#trace')
 assert((await p.textContent('#range')).includes('40 to 1280'))
 await p.selectOption('#hold','1')
 assert((await p.textContent('#range')).includes('40 to 40'))
 assert.equal(await p.textContent('#trace'),phase)
 await p.selectOption('#src','3')
 await p.fill('#hz','10')
 await p.fill('#block','48')
 console.log(width,p.url(),await p.textContent('#trace'))
 }
 }finally{await b.close()}
})()
