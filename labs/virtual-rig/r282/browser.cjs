const {chromium}=require('playwright'),assert=require('node:assert/strict')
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
 const start=AudioBufferSourceNode.prototype.start
 AudioBufferSourceNode.prototype.start=function(...args){
 window.channels=[0,1].map(i=>this.buffer.getChannelData(i).some(Boolean))
 return start.call(this,...args)
 }
 })
 p.setDefaultTimeout(4000)
 p.on('pageerror',e=>console.error(e.message))
 for(const hosted of [true,false]){
 if(hosted){
 await p.goto('http://127.0.0.1:8106/minimidi/virtual-rig/')
 await p.click('a[href="r282/"]')
 }else{
 await p.context().setOffline(true)
 await p.goto('file://'+require('path').resolve('build/index.html'))
 }
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 assert.match(await p.innerText('#job'),/601 ticks · RR deferred/)
 assert.equal(await p.evaluate(()=>window.channels),undefined)
 await p.click('#late')
 assert.match(await p.innerText('#job'),/400 ticks · RR served/)
 await p.fill('#patch','48')
 await p.fill('#seek','47')
 assert.match(await p.innerText('#panel'),/pending/)
 await p.click('#change')
 assert.match(await p.innerText('#route'),/Pulse/)
 assert.match(await p.innerText('#panel'),/Revision 2/)
 assert.match(await p.innerText('#plan'),/Context · Pulse port B/)
 await p.click('#swap')
 assert.match(await p.innerText('#plan'),/Direct · Pulse port A/)
 await p.click('[data-sound]');await p.click('#play')
 assert.deepEqual(await p.evaluate(()=>window.channels),[true,true])
 await p.click('#stop');await p.click('[data-sound]')
 assert.equal(await p.innerText('[data-sound]'),'Enable sound')
 console.log(hosted?'hosted':'offline','PASS 375px, overrun toggle, pending to applied, swap, silent launch and disconnected stereo')
 }
 }finally{await b.close()}
})()
