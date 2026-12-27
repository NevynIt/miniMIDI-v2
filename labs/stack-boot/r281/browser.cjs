const {chromium}=require('playwright'),assert=require('node:assert/strict'),traces=require('./trace.json')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 const p=await b.newPage({viewport:{width:390,height:820}})
 p.setDefaultTimeout(4000)
 await p.goto(process.argv[2]||'http://127.0.0.1:8102/')
 await p.locator('a[href="r281.html"]').click()
 await p.waitForSelector('button')
 for(const [path,runs] of Object.entries(traces)){
  await p.selectOption('#path',path)
  for(const [i,rows] of runs.entries()){
   if(runs.length>1)await p.selectOption('#trial',String(i+1))
   for(const [j,row] of rows.entries()){
    await p.locator('button').nth(j).click()
    assert.deepEqual(await p.locator('i').evaluateAll(ns=>ns.map(n=>Number(n.title))),row.pcm)
    assert((await p.textContent('h2')).includes((row.elapsed/1e6).toFixed(2)))
   }
  }
 }
 assert.equal(await p.locator('nav a').first().getAttribute('href'),'/minimidi')
 console.log('16 physical rows OK')
 }finally{await b.close()}
})()
