const {chromium}=require('playwright'),assert=require('assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 for(const width of [360,1280]){
 const p=await b.newPage({viewport:{width,height:800}})
 await p.goto(process.argv[2]+'/demos.html')
 await p.click('a[href="numeric208.html"]')
 assert((await p.textContent('#test')).startsWith('65536 /'))
 assert((await p.textContent('#result')).endsWith(' -1'))
 await p.click('#full')
 assert((await p.textContent('#result')).includes('multiply 32767'))
 await p.focus('#phase');await p.keyboard.press('End')
 assert((await p.textContent('#lookup')).includes('Cell 255'))
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 console.log(width,'passed')
 }
 }finally{await b.close()}
})()
