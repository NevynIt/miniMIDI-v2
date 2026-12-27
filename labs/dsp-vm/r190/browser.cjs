const {chromium}=require('playwright'),assert=require('node:assert')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--no-sandbox']})
 try{
 const p=await b.newPage({offline:true})
 await p.goto(require('url').pathToFileURL(process.cwd()+'/lens.html').href)
 await p.setInputFiles('#file','example.cpb')
 await p.locator('button').nth(2).click()
 assert((await p.textContent('#detail')).includes('1088 · raw 63'))
 await p.selectOption('#field','339')
 assert((await p.textContent('#detail')).includes('1363'))
 await p.setInputFiles('#file',{name:'short.cpb',mimeType:'application/octet-stream',buffer:Buffer.alloc(339)})
 await p.waitForSelector('text=Unrecognized length')
 assert.equal(await p.locator('button').count(),0)
 console.log('Offline Chromium passed')
 }finally{await b.close()}
})()
