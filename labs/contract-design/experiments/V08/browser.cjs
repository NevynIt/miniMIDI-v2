const {chromium}=require('playwright'),assert=require('node:assert/strict'),http=require('node:http'),fs=require('fs')
const server=http.createServer((req,res)=>{
 const f=req.url.slice(1)||'index.html'
 if(!['index.html','slice.cpp','CHECKS.md'].includes(f))return res.writeHead(404).end()
 res.setHeader('Content-Type',f==='index.html'?'text/html':'text/plain')
 res.end(fs.readFileSync(f))
})
server.listen(0,'127.0.0.1',async()=>{
 const b=await chromium.launch({args:['--mute-audio']})
 try{
 const p=await b.newPage({viewport:{width:375,height:720}})
 p.setDefaultTimeout(4000)
 await p.addInitScript(()=>{
 window.AudioContext=class extends AudioContext{constructor(){super({sinkId:{type:'none'}})}}
 const connect=AudioNode.prototype.connect
 AudioNode.prototype.connect=function(node,...args){
 if(node===this.context.destination){window.g=this;return node}
 return connect.call(this,node,...args)
 }
 const start=AudioBufferSourceNode.prototype.start
 AudioBufferSourceNode.prototype.start=function(){window.nonzero=this.buffer.getChannelData(0).some(Boolean);start.call(this)}
 })
 const url='http://127.0.0.1:'+server.address().port+'/'
 await p.goto(url)
 await p.waitForFunction(()=>document.querySelector('output').textContent.length)
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth&&!window.g))
 for(const f of ['slice.cpp','CHECKS.md'])assert.deepEqual(await(await p.request.get(url+f)).body(),fs.readFileSync(f))
 for(let i=0;i<6;i++){
 await p.selectOption('#mode',{index:i})
 await p.click('#remote')
 assert.match(await p.innerText('output'),i===5?/· 32$/:/3000/)
 await p.click('#play')
 await p.waitForFunction(()=>window.nonzero&&document.querySelector('progress').value>0)
 await p.click('#mute')
 assert.equal(await p.evaluate(()=>g.gain.value),0)
 await p.click('#stop');await p.click('#mute')
 assert.equal(await p.evaluate(()=>document.querySelector('progress').value),0)
 }
 console.log('PASS local HTTP 375px, six modes, links, source bytes, nonzero preview, progress, mute and stop, disconnected output')
 }finally{await b.close();server.close()}
})
