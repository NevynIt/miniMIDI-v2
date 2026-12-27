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
 await p.click('a[href="r283/"]')
 }else{
 await p.context().setOffline(true)
 await p.goto('file://'+require('path').resolve('build/index.html'))
 }
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 assert.equal(await p.evaluate(()=>window.channels),undefined)
 for(let i=0;i<4;i++){
  await p.selectOption('#target',{index:i})
  await p.click('#gap')
  assert.equal(await p.locator('.gap').count(),i?1:0)
  if(i)assert.match(await p.locator('.gap').innerText(),new RegExp('Worker '+i))
  const trace=require('./build/'+i+'.json')
  assert((await p.innerText('#digest')).includes(trace.mix))
  await p.click('#join')
  assert.equal(await p.locator('.gap').count(),0)
  for(let k=0;k<3;k++)assert((await p.locator('article').nth(k).innerText()).includes('Ticket '+trace.trace[38].tickets[k]))
  await p.fill('#seek','97')
  assert.match(await p.innerText('#lead'),/95 → 97/)
 }
 await p.click('[data-sound]');await p.click('#play')
 assert.deepEqual(await p.evaluate(()=>window.channels),[true,true])
 await p.click('#stop');await p.click('[data-sound]')
 assert.equal(await p.innerText('[data-sound]'),'Enable sound')
 console.log(hosted?'hosted':'offline','PASS 375px, four traces, tickets, gap, lead, silent launch and disconnected stereo')
 }
 }finally{await b.close()}
})()
