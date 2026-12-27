const {chromium}=require('playwright'),assert=require('node:assert/strict'),trace=require('./trace.json')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 const p=await b.newPage({viewport:{width:390,height:820}})
 p.setDefaultTimeout(5000)
 await p.goto(process.argv[2]||'http://127.0.0.1:8102/')
 await p.locator('a[href="r255.html"]').click()
 await p.waitForFunction(()=>document.querySelector('output')?.textContent.includes('Wrong phase'))
 const indices=[13,17,19,22,26,25,26]
 for(const [button,index] of indices.entries()){
  await p.locator('button').nth(button).click()
  assert.equal(await p.locator('input').inputValue(),String(index))
  assert((await p.locator('pre').textContent()).includes(trace[index].port))
 }
 for(const [i,row] of trace.entries()){
  await p.locator('input').evaluate((el,n)=>{el.value=n;el.dispatchEvent(new Event('input'))},i)
  const text=await p.locator('pre').textContent()
  assert(text.includes(row.port)&&text.includes('Epoch      '+row.epoch)&&text.includes('Writes     '+row.writes))
 }
 assert.equal(await p.locator('a').first().getAttribute('href'),'/minimidi')
 console.log('Served index, all 39 trace steps, seven buttons and Labs link passed')
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
