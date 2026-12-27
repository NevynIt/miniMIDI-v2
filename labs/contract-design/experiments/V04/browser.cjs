const {chromium}=require('playwright'),fs=require('fs'),assert=require('node:assert/strict')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio']})
 try{
 const p=await b.newPage(),errors=[]
 p.on('pageerror',e=>errors.push(e.message))
 const root=process.argv[2]+'/V04/'
 for(const width of [360,1280]){
  await p.setViewportSize({width,height:800})
  assert((await p.goto(root)).ok())
  assert.equal(await p.getAttribute('header a','href'),'/minimidi')
  assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
  for(const row of fs.readFileSync('golden.csv','utf8').trim().split('\n').slice(1)){
   const a=row.split(',')
   for(const [i,id] of ['s','p','g','c'].entries())await p.selectOption('#'+id,a[i])
   assert.equal(await p.textContent('#count'),a[9]+' missed ticks')
  }
 }
 for(const name of await p.locator('footer a').evaluateAll(as=>as.map(a=>a.getAttribute('href')))){
  const r=await p.request.get(root+name)
  assert.deepEqual(await r.body(),fs.readFileSync(name==='source.zip'?'../../web/V04/'+name:name))
 }
 await p.click('header a:nth-child(2)')
 assert.equal(p.url(),process.argv[2]+'/')
 assert.deepEqual(errors,[])
 console.log('PASS 360/1280, all 36 settings, downloads and navigation')
 }finally{await b.close()}
})()
