const {chromium}=require('playwright'),assert=require('assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox','--disable-audio-output']})
 try{
 for(const width of [360,1280]){
 const p=await b.newPage({viewport:{width,height:820}})
 p.setDefaultTimeout(4000)
 p.on('pageerror',console.error)
 await p.goto((process.argv[2]||'http://172.28.0.2:8101/')+'demos.html')
 await p.click('a[href="window266.html"]')
 await p.waitForSelector('#knobs input')
 assert(await p.isDisabled('#play'))
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert((await p.textContent('#trace')).includes('149/149'))
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 await p.click('#sound');await p.click('#play');await p.click('#sound')
 assert(await p.isDisabled('#play'))
 await p.fill('#cc','127')
 assert((await p.textContent('#trace')).includes('32767'))
 await p.click('#sound')
 for(const [i,msg] of ['forward','Register','input count'].entries()){
  await p.selectOption('#bad',String(i+1))
  assert((await p.textContent('#trace')).includes(msg)&&await p.isDisabled('#play'))
 }
 await p.selectOption('#bad','0')
 assert(!await p.isDisabled('#play'))
 await p.click('#sound')
 console.log(width,p.url(),await p.textContent('#trace'))
 }
 }finally{await b.close()}
})()
