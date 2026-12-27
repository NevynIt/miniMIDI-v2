const {chromium}=require('playwright'),assert=require('assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox','--disable-audio-output']})
 try{
 for(const width of [360,1280]){
 const p=await b.newPage({viewport:{width,height:820}})
 p.setDefaultTimeout(4000)
 p.on('pageerror',console.error)
 await p.goto((process.argv[2]||'http://172.28.0.2:8101/')+'demos.html')
 await p.click('a[href="cursor230.html"]')
 await p.waitForSelector('#knobs input')
 assert(await p.isDisabled('#play'))
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert((await p.textContent('#trace')).includes('frame 16000 + 8000/65536'))
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 await p.click('#sound');await p.click('#play');await p.click('#sound')
 assert(await p.isDisabled('#play'))
 await p.selectOption('#hz','48000')
 await p.selectOption('#channel','1')
 await p.fill('#pitch','12')
 assert((await p.textContent('#trace')).includes('frame 0 + 0/65536'))
 await p.fill('#block','751')
 assert((await p.textContent('#trace')).includes('frame 64 + 0/65536'))
 console.log(width,p.url(),await p.textContent('#trace'))
 }
 }finally{await b.close()}
})()
