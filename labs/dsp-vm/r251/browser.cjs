const {chromium}=require('playwright'),assert=require('assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox','--disable-audio-output']})
 try{
 for(const width of [360,1280]){
 const p=await b.newPage({viewport:{width,height:820}})
 p.setDefaultTimeout(4000)
 p.on('pageerror',console.error)
 await p.goto((process.argv[2]||'http://172.28.0.2:8101/')+'demos.html')
 await p.click('a[href="level251.html"]')
 await p.waitForSelector('#knobs input')
 assert(await p.isDisabled('#play'))
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert((await p.textContent('#trace')).includes('out 20000'))
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 await p.click('#sound');await p.click('#play');await p.click('#sound')
 assert(await p.isDisabled('#play'))
 const trace=()=>p.textContent('#trace')
 const wave=()=>p.evaluate(()=>document.querySelector('canvas').toDataURL())
 const wet=await wave()
 await p.selectOption('#change','1')
 assert.notEqual(await wave(),wet)
 await p.selectOption('#change','0')
 const traces=new Set()
 for(let n=1;n<=5;n++){
 await p.selectOption('#mode',String(n))
 traces.add(await trace())
 }
 assert.equal(traces.size,5)
 await p.fill('#gain','0')
 assert((await trace()).includes('In 0 → out 0'))
 await p.fill('#gain','100')
 await p.fill('#block','750')
 console.log(width,p.url(),await p.textContent('#trace'))
 }
 }finally{await b.close()}
})()
