const {chromium}=require('playwright'),assert=require('node:assert/strict'),fs=require('fs')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input']})
 try{
 const p=await b.newPage({viewport:{width:375,height:800}})
 await p.addInitScript(()=>{
 window.AudioContext=class extends AudioContext{constructor(){super({sinkId:{type:'none'}})}}
 const connect=AudioNode.prototype.connect
 AudioNode.prototype.connect=function(node,...args){
 if(node===this.context.destination)return node
 return connect.call(this,node,...args)
 }
 })
 p.setDefaultTimeout(4000)
 p.on('pageerror',e=>console.error(e.message))
 for(const hosted of [true,false]){
 if(hosted){
 await p.goto('http://127.0.0.1:8106/minimidi/virtual-rig/')
 await p.click('a[href="r274/"]')
 }else{
 await p.context().setOffline(true)
 await p.goto('file://'+require('path').resolve('build/index.html'))
 }
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 assert.equal(await p.locator('figure').count(),4)
 for(const target of [0,1])for(const route of [0,1]){
 await p.selectOption('#target',{index:target})
 await p.selectOption('#route',{index:route})
 const download=p.waitForEvent('download')
 await p.click('#save')
 const file=await (await download).path()
 assert(fs.readFileSync(file).equals(fs.readFileSync('build/'+target+route+'.json')))
 console.log(hosted?'hosted':'offline',target,route,'exact export')
 }
 for(const [id,bad,good] of [['pb','80001','80000'],['rr','22999','23000'],['pin','5','4']]){
 const edit=v=>id==='pin'?p.selectOption('#pin',v):p.fill('#'+id,v)
 await edit(bad)
 assert(await p.isDisabled('#save')&&await p.isDisabled('#play'))
 console.log(await p.innerText('#status'))
 await edit(good)
 assert(await p.isEnabled('#save'))
 }
 await p.click('[data-sound]');await p.click('#play')
 assert.match(await p.innerText('#status'),/Preview started/)
 await p.click('#stop');await p.click('[data-sound]')
 assert.equal(await p.innerText('[data-sound]'),'Enable sound')
 }
 }finally{await b.close()}
})()
