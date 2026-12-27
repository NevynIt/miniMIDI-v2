const {chromium}=require('playwright'),assert=require('assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox','--disable-audio-output']})
 try{
 for(const width of [360,1280]){
 const p=await b.newPage({viewport:{width,height:820}})
 p.setDefaultTimeout(4000)
 p.on('pageerror',console.error)
 await p.goto((process.argv[2]||'http://172.28.0.2:8101/')+'demos.html')
 await p.click('a[href="layers249.html"]')
 await p.waitForSelector('#knobs input')
 assert(await p.isDisabled('#play'))
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert((await p.textContent('#trace')).includes('3 warm · 3 bright · 3 tails · 4 steals'))
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 await p.click('#sound');await p.click('#play');await p.click('#sound')
 assert(await p.isDisabled('#play'))
 await p.locator('#knobs input').nth(1).fill('700')
 assert((await p.textContent('#trace')).includes('5 warm · 1 bright · 1 tails · 1 steals'))
 await p.fill('#block','1065')
 assert((await p.textContent('#trace')).includes('0 warm · 0 bright · 0 tails'))
 console.log(width,p.url(),await p.textContent('#trace'))
 }
 }finally{await b.close()}
})()
