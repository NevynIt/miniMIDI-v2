const {chromium}=require('playwright'),assert=require('node:assert/strict')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio']})
 try{
 const p=await b.newPage({viewport:{width:375,height:800}})
 const errors=[]
 p.on('pageerror',e=>errors.push(e.message))
 p.setDefaultTimeout(3000)
 const root='http://127.0.0.1:8105/'
 await p.goto(root)
 await Promise.all([p.waitForURL('**/?prefetch'),p.click('[href="?prefetch"]')])
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 const result=async()=>{const line=await p.textContent('#result');console.log(line);return line}
 assert.match(await result(),/^5 silent blocks · First pass at 6 KiB/)
 await p.click('#fit')
 assert.match(await result(),/^0 silent/)
 await p.selectOption('#skip','32')
 assert.match(await result(),/First pass at 8 KiB/)
 await p.selectOption('#mode',{index:1})
 assert.match(await result(),/aborted/)
 await p.click('#fit')
 assert.match(await result(),/flushed/)
 await p.selectOption('#mode',{index:2})
 await p.locator('#gap').press('End')
 await result()
 await p.locator('#cursor').press('End')
 assert.match(await p.textContent('#detail'),/Block 511/)
 assert.equal(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true)
 for(const [query,title] of [['storage','Storage in flight'],['async','When is it ready'],['exchange','Night Crossing']]){
   await p.goto(root+'?'+query);assert((await p.title()).includes(title))
 }
 assert.deepEqual(errors,[])
 console.log('PASS mobile, trace, controls, navigation, three existing routes')
 }finally{await b.close()}
})()
