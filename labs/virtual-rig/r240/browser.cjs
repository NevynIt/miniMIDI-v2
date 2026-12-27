const {chromium}=require('playwright'),assert=require('node:assert/strict')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input']})
 try{
 const p=await b.newPage({viewport:{width:375,height:800}})
 p.setDefaultTimeout(4000)
 p.on('pageerror',e=>console.error(e.message))
 for(const hosted of [true,false]){
 if(hosted){
 await p.goto('http://127.0.0.1:8106/minimidi/virtual-rig/')
 await p.click('a[href="r240/"]')
 }else{
 await p.context().setOffline(true)
 await p.goto('file://'+require('path').resolve('build/index.html'))
 }
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 async function check(id,expected,value){
 await p.click('#'+id)
 const row=await p.innerText('li:first-child')
 console.log(hosted?'hosted':'offline',row)
 assert(row.includes(expected))
 for(const c of [0,1])assert.equal(await p.innerText('#actual'+c),value)
 }
 await check('race','Queued','64 · Open')
 await check('next','Applied','100 · Open')
 await check('next','Stale revision','100 · Open')
 await check('repeat1','Duplicate','100 · Open')
 await check('send1','Queued','100 · Open')
 await check('connect1','snapshot','100 · Open')
 await check('repeat1','Expired ticket','100 · Open')
 await check('next','Expired ticket','100 · Open')
 await check('mute1','Queued','100 · Open')
 await check('next','Applied','100 · Muted')
 await check('reset','Connected','64 · Open')
 }
 }finally{await b.close()}
})()
