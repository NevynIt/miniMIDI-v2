const {chromium}=require('playwright'),assert=require('node:assert/strict'),gold=require('./golden.json')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 const p=await b.newPage({viewport:{width:390,height:820}})
 p.setDefaultTimeout(5000)
 await p.goto(process.argv[2]||'http://127.0.0.1:8102/')
 await p.locator('a[href="r236.html"]').click()
 for(const [name,rows] of Object.entries(gold)){
 await p.selectOption('select',name)
 assert.deepEqual(await p.locator('li').allTextContents(),rows)
 assert.equal(await p.locator('output').textContent(),rows[10])
 await p.getByText('Next',{exact:true}).click()
 assert.equal(await p.locator('output').textContent(),rows[11])
 await p.getByText('Previous',{exact:true}).click()
 }
 assert.equal(await p.locator('a').first().getAttribute('href'),'/minimidi')
 console.log('Served index, all eight trace selections, step buttons and Labs link passed')
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
