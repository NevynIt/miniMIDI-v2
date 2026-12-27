const {chromium}=require('playwright'),assert=require('node:assert/strict')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input']})
 try{
 const p=await b.newPage({viewport:{width:375,height:800}})
 p.on("pageerror",e=>console.log(e.message));p.on("console",m=>console.log(m.text().slice(0,120)))
 await p.goto('http://127.0.0.1:8106/minimidi/virtual-rig/')
 await p.click('a[href="r270/"]')
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 const report=async()=>JSON.parse(await p.textContent('#report')).report
 assert.deepEqual(await report(),require('./golden.json'))
 for(const n of require('./inputs.json').nodes){
  await p.selectOption('#node',n.id)
  await p.fill('#index','100')
  assert((await p.innerText('#audit')).includes(n.counts[100]+' instructions'))
  console.log(n.id,await p.innerText('#audit'))
 }
 for(let index=1;index<=4;index++){
  await p.selectOption('#fault',{index})
  assert(!(await report()).accepted)
  console.log(await p.innerText('#status'))
 }
 await p.selectOption('#fault',{index:0})
 for(const [id,value,ok] of [['pb',81000,false],['pb',80000,true],['frames',135,false],['frames',136,true]]){
  await p.fill('#'+id,String(value))
  assert.equal((await report()).accepted,ok)
  console.log(id,value,await p.innerText('#status'))
 }
 assert.match(await p.innerText('#trace'),/1001 ticks · RR deferred · deadline missed/)
 }finally{await b.close()}
})()
