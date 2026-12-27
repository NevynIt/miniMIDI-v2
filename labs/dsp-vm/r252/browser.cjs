const {chromium}=require('playwright'),assert=require('assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 for(const width of [360,1280]){
 const p=await b.newPage({viewport:{width,height:800}})
 await p.goto(process.argv[2]+'/demos.html')
 await p.click('a[href="audit252.html"]')
 for(let index=0;index<8;index++){
 await p.selectOption('#which',{index})
 assert((await p.textContent('#result')).includes('Passed'))
 await p.click('#next')
 assert((await p.textContent('#access')).includes('W '))
 await p.click('#last')
 assert((await p.textContent('#value')).includes(index<4?'1817':'1307'))
 }
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 console.log(width,'passed')
 }
 }finally{await b.close()}
})()
