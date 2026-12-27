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
 await Promise.all([p.waitForURL('**/?recover'),p.click('[href="?recover"]')])
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 async function verify(take,ack){
  const value=await p.textContent('#restored')
  assert.equal(value,'Take '+take+' · level '+(take===2?65:89))
  assert.equal(await p.textContent('#live'),'Level 111')
  assert.equal(await p.textContent('#ack'),'Last acknowledged generation '+ack+' · recovered generation '+take)
  console.log(await p.textContent('#stamp'),value,'ack',ack)
 }
 await verify(2,2)
 await p.click('#next');await verify(3,2)
 await p.click('#end');await verify(3,3)
 await p.selectOption('#mode',{index:1});await verify(2,2)
 await p.selectOption('#mode',{index:2});await verify(3,2)
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 for(const [query,title] of [['objects','Pinned revisions'],['prefetch','Lead time'],['storage','Storage in flight'],['async','When is it ready'],['exchange','Night Crossing']]){
   await p.goto(root+'?'+query);assert((await p.title()).includes(title))
 }
 assert.deepEqual(errors,[])
 console.log('PASS mobile, controls, navigation, five existing routes')
 }finally{await b.close()}
})()
