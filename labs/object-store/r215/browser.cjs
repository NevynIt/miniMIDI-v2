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
 await Promise.all([p.waitForURL('**/?async'),p.click('[href="?async"]')])
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 for(const m of [0,1,2]){
  await p.selectOption('#mode',{index:m})
  await p.locator('#delay').press('End')
  assert.equal(await p.locator('#line button').count(),30)
  const fields=()=>p.locator('dd').allTextContents()
  assert.deepEqual((await fields()).slice(2,5),['BUSY','0 B','BUSY'])
  await p.click('#next')
  const row=await fields()
  console.log(m,row.join(' '))
  assert.equal(row[2],['READY','CANCELLED','FAILED'][m])
  assert.equal(row[3],m?'0 B':'64 B')
  await p.click('#jump')
  assert.equal((await fields())[5],'ERROR')
  assert.equal(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true)
 }
 await p.goto(root+'?exchange')
 assert.match(await p.title(),/Night Crossing/)
 assert.deepEqual(errors,[])
 console.log('PASS Labs origin, mobile layout, home link, three outcomes, reuse, Circuit route')
 }finally{await b.close()}
})()
