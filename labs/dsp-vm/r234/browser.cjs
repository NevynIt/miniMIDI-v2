const {chromium}=require('playwright'),assert=require('assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 for(const width of [360,1280]){
 const p=await b.newPage({viewport:{width,height:800}})
 await p.goto(process.argv[2]+'/demos.html')
 await p.click('a[href="link234.html"]')
 assert((await p.textContent('#dest')).includes('Output B'))
 await p.focus('#cursor');await p.keyboard.press('ArrowLeft')
 assert((await p.textContent('#dest')).includes('Output A'))
 await p.keyboard.press('ArrowRight')
 await p.selectOption('#cpu','cortex-m33')
 await p.selectOption('#base','20018000')
 await p.selectOption('#mode','direct')
 assert((await p.textContent('#dest')).includes('Output A'))
 assert((await p.textContent('#map')).includes('sink234'))
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 console.log(width,'passed')
 }
 }finally{await b.close()}
})()
