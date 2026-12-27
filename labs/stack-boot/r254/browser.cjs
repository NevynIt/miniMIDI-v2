const {chromium}=require('playwright'),assert=require('node:assert/strict'),traces=require('./trace.json')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 const p=await b.newPage({viewport:{width:390,height:820}})
 p.setDefaultTimeout(4000)
 await p.goto(process.argv[2]||'http://127.0.0.1:8102/')
 await p.locator('a[href="r254.html"]').click()
 await p.waitForSelector('section.invalid')
 const click=name=>p.getByRole('button',{name,exact:true}).click()
 for(const [key,rows] of Object.entries(traces)){
  const [node,fault]=key.split('-')
  await p.locator('select').first().selectOption(node)
  await p.locator('select').last().selectOption(fault)
  const failed=rows.findIndex(x=>x.op==='invalid'&&x.detail!=='withdraw')
  assert.equal(await p.locator('input').inputValue(),String(failed))
  assert((await p.locator('output').textContent()).includes(rows[failed].detail))
  await click('Next');await click('Previous');await click('Fault')
  assert.equal(await p.locator('section').nth(+node-1).getAttribute('class'),'invalid')
  await click('Rejoin')
  assert.equal(await p.locator('section.live').count(),3)
  assert.match(await p.locator('output').textContent(),/zero runtime SWD/)
 }
 assert.equal(await p.locator('a').first().getAttribute('href'),'/minimidi')
 console.log('Served index, 24 fault and recovery selections, step buttons and Labs link passed')
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
