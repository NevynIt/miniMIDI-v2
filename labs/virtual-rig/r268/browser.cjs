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
 await p.click('a[href="r268/"]')
 }else{
 await p.context().setOffline(true)
 await p.goto('file://'+require('path').resolve('build/index.html'))
 }
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 assert.equal(await p.evaluate(()=>window.channels),undefined)
 const click=s=>p.click(s),tick=()=>click('#next'),last=()=>p.innerText('#log li:first-child')
 await click('#race');await tick()
 assert.equal(await p.innerText('#applied'),'Level 77')
 await tick();await tick()
 assert.match(await last(),/duplicate or late/)
 await click('#send button:nth-child(3)');await tick()
 assert.match(await last(),/Dropped/)
 await click('#send button:nth-child(4)');await tick();await tick()
 assert.match(await last(),/duplicate or late/)
 await click('#send button:nth-child(2)');await click('#join');await click('#join')
 await tick();await tick();await tick()
 assert.match(await last(),/expired ticket/)
 for(let i=0;i<5;i++)await click('#send button:first-child')
 assert.match(await last(),/busy/)
 await click('#join')
 await p.click('[data-sound]');await p.click('#play')
 assert.deepEqual(await p.evaluate(()=>window.channels),[true,true])
 await p.click('#stop');await p.click('[data-sound]')
 assert.equal(await p.innerText('[data-sound]'),'Enable sound')
 console.log(hosted?'hosted':'offline','PASS 375px, delay, reorder, loss, duplicate, ticket, busy, silent launch and disconnected stereo')
 }
 }finally{await b.close()}
})()
