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
 await Promise.all([p.waitForURL('**/?objects'),p.click('[href="?objects"]')])
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 await p.locator('#delay').press('End')
 for(let m=0;m<4;m++){
   await p.selectOption('#mode',{index:m})
   assert.match(await p.textContent('#fresh'),/Revision 1/)
   if(m<2)assert.match(await p.textContent('#detail'),/Write complete/)
   await p.click('#end')
   const fields=await p.locator('dd').allTextContents()
   const a=await p.textContent('#old'),b=await p.textContent('#fresh')
   console.log(m,a,b,fields.join(' '))
   assert.equal(fields[2],['Ready','Failed','Offline','Cancelled'][m])
   assert.equal(fields[4],'Stale')
   assert.equal(a,m===2?'Offline':'Revision 1 · bank A')
   assert.equal(b,m===0?'Revision 2 · bank B':a)
   assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 }
 for(const [query,title] of [['prefetch','Lead time'],['storage','Storage in flight'],['async','When is it ready'],['exchange','Night Crossing']]){
   await p.goto(root+'?'+query);assert((await p.title()).includes(title))
 }
 assert.deepEqual(errors,[])
 console.log('PASS mobile, trace, controls, navigation, four existing routes')
 }finally{await b.close()}
})()
