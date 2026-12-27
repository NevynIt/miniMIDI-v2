const {chromium}=require('playwright'),assert=require('node:assert/strict')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input']})
 try{
 const p=await b.newPage({viewport:{width:375,height:800}})
 await p.goto('http://127.0.0.1:8106/minimidi/virtual-rig/')
 await p.click('a[href="r214/"]')
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 for(const n of [400,401,700,701]){
 await p.click('[data-p="'+n+'"]')
 const rows=await p.locator('figure').allTextContents()
 assert.equal(rows.length,8)
 assert.equal(rows[1].includes('Miss'),n>700)
 assert.equal(rows[1].includes('Deferred'),n>400)
 assert(rows[2].includes(n>400?'RR 1':'RR 0'))
 console.log(rows[1],rows[2])
 }
 await p.fill('#rr','401')
 assert.match(await p.locator('figure').nth(5).innerText(),/Miss/)
 console.log('PASS core 1 RR miss, 375px, Labs anchor')
 }finally{await b.close()}
})()
