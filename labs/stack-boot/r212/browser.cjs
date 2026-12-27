const {chromium}=require('playwright'),assert=require('node:assert/strict'),fs=require('node:fs');
(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 const p=await b.newPage({viewport:{width:390,height:820}})
 p.setDefaultTimeout(5000)
 await p.goto(process.argv[2]||'http://127.0.0.1:8102/')
 await p.locator('a[href="r212.html"]').click()
 for(const m of ['RP2040','RP2350']){
 await p.getByText(m,{exact:true}).click()
 assert.equal(await p.locator('#canonical').textContent(),fs.readFileSync(m+'.golden','utf8'))
 }
 await p.getByText('Model +8 MiB').click()
 assert.match(await p.locator('output').textContent(),/Valid/)
 await p.getByText('Try missing RAM').click()
 assert.match(await p.locator('output').textContent(),/resource absent/)
 assert.equal(await p.locator('#canonical').textContent(),'')
 await p.locator('textarea').fill('{}')
 assert.match(await p.locator('output').textContent(),/required/)
 assert.equal(await p.locator('a').first().getAttribute('href'),'/minimidi')
 console.log('Served index, mobile browser goldens, expanded, missing, edit and return link passed')
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
