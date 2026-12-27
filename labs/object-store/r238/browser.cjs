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
 await Promise.all([p.waitForURL('**/?storage'),p.click('[href="?storage"]')])
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 for(const m of [0,1,2,3,4]){
  await p.selectOption('#mode',{index:m})
  await p.selectOption('#delay','60')
  const fields=()=>p.locator('dd').allTextContents()
  const fail=m===2||m===3
  assert.deepEqual((await fields()).slice(1,4),[fail?'512 B':'2048 B','Busy','0 B'])
  await p.click('#next')
  const row=await fields()
  console.log(m,row.join(' '))
  assert.equal(row[2],fail?'Failed':'Ready')
  assert.equal(row[3],fail?'0 B':'2048 B')
  if(m===1){
    assert.equal(row[4],'Busy')
    await p.click('#end')
    assert.equal((await fields())[4],'Ready')
  }
  assert.equal(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true)
 }
 await p.goto(root+'?async')
 assert.match(await p.title(),/When is it ready/)
 await p.goto(root+'?exchange')
 assert.match(await p.title(),/Night Crossing/)
 assert.deepEqual(errors,[])
 console.log('PASS Labs origin, mobile layout, home link, five transfers, flush, queue and Circuit routes')
 }finally{await b.close()}
})()
