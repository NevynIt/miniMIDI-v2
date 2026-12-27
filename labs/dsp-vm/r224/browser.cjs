const {chromium}=require('playwright'),assert=require('assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox','--disable-audio-output']})
 try{
 for(const width of [360,1280]){
 const p=await b.newPage({viewport:{width,height:820}})
 p.setDefaultTimeout(4000)
 p.on('pageerror',console.error)
 await p.goto((process.argv[2]||'http://172.28.0.2:8101/')+'demos.html')
 await p.click('a[href="values224.html"]')
 await p.waitForSelector('#knobs input')
 assert(await p.isDisabled('#play'))
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert((await p.textContent('#trace')).includes('1209'))
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 await p.click('#sound');await p.click('#play');await p.click('#sound')
 assert(await p.isDisabled('#play'))
 await p.selectOption('#order','1')
 assert(/Knob +4 +3928/.test(await p.textContent('#trace')))
 await p.selectOption('#partial','1')
 const trace=await p.textContent('#trace')
 assert(/Peer +1 +2400/.test(trace)&&/Retry +2 +3928/.test(trace))
 await p.fill('#knob','0')
 assert((await p.textContent('#trace')).includes('-10000'))
 console.log(width,p.url(),await p.textContent('#trace'))
 }
 }finally{await b.close()}
})()
