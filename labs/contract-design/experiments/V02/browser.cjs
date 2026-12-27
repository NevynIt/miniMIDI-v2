const {chromium}=require("playwright"),assert=require("assert"),fs=require('fs')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 for(const width of [320,1280]){
 const p=await b.newPage({viewport:{width,height:820}})
 p.setDefaultTimeout(4500)
 await p.goto(process.argv[2])
 assert(await p.isDisabled('#play'))
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 for(const link of await p.locator('nav a').evaluateAll(a=>a.map(x=>x.getAttribute('href')))){
 const resp=await p.request.get(new URL(link,p.url()).href)
 assert((await resp.body()).equals(fs.readFileSync(link)))
 }
 await p.selectOption('#count','8')
 assert((await p.textContent('#cost')).includes('18138'))
 await p.selectOption('#mode','1')
 assert((await p.textContent('#cost')).includes('18015'))
 await p.click('#mute');await p.click('#play')
 await p.evaluate(()=>{window.an=context.createAnalyser();gain.connect(an);window.peak=()=>{let t=new Float32Array(an.fftSize);an.getFloatTimeDomainData(t);return Math.max(...t.map(Math.abs))}})
 await p.waitForFunction(()=>peak()>.001&&document.querySelector('#cursor').value>20)
 await p.click('#mute')
 await p.waitForFunction(()=>!source&&peak()===0)
 await p.click('#mute');await p.click('#play');await p.waitForFunction(()=>peak()>.001)
 await p.click('#stop');await p.waitForFunction(()=>!source&&peak()===0)
 await p.fill('#cursor','825')
 assert((await p.textContent('#readout')).includes('MIDI 76'))
 console.log(width,'play, sync, mute, stop, counts, links, downloads passed')
 }
 }finally{await b.close()}
})()
