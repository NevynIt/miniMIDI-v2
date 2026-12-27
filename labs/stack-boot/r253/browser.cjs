const {chromium}=require('playwright'),assert=require('node:assert/strict')
;(async()=>{
 const {allocate,fixture}=await import('./allocator.mjs')
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 const p=await b.newPage({viewport:{width:390,height:820}})
 p.setDefaultTimeout(5000)
 await p.goto(process.argv[2]||'http://127.0.0.1:8102/')
 await p.locator('a[href="r253.html"]').click()
 await p.waitForFunction(()=>document.querySelector('output')?.textContent.includes('Fits'))
 const choose=(i,index)=>p.locator('select').nth(i).selectOption({index})
 const plan=p.locator('pre').last()
 for(let i=0;i<3;i++){
  await choose(0,i)
  for(let j=0;j<2;j++){
   await choose(1,j)
   assert.deepEqual(JSON.parse(await plan.textContent()),allocate([fixture(i?'RP2350':'RP2040',j?65536:4096,i===2)]))
  }
 }
 for(let i=1;i<=5;i++){
  await choose(2,i)
  assert.match(await p.locator('output').textContent(),/Refused/)
  assert.equal(await plan.textContent(),'')
 }
 await choose(2,0);await choose(1,2)
 assert.match(await p.locator('output').textContent(),/no compatible/)
 assert.equal(await p.locator('a').first().getAttribute('href'),'/minimidi')
 console.log('Served index, six Node/browser plans, six refusals, stale plan clearing and Labs link passed')
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
