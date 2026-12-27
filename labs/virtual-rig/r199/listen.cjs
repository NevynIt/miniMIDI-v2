const {chromium}=require('playwright'),assert=require('node:assert/strict'),fs=require('fs')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input']})
 try{
 const p=await b.newPage(), requests=[]
 async function wait(fn){for(let i=0;i<4000;i++){if(await p.evaluate(fn))return;await p.waitForTimeout(70)}throw Error(await p.innerText("#status"))}
 await p.addInitScript(()=>{window.AudioContext=class extends AudioContext{constructor(){super({sinkId:{type:'none'}})}}})
 await p.goto('http://127.0.0.1:8111/circuit/')
 p.on('request',r=>requests.push(r.url()))
 await p.setInputFiles('#files',{name:'bad.zip',buffer:Buffer.from('PK'),mimeType:'application/zip'})
 await wait(()=>$('status').textContent.includes('failed'))
 await p.setInputFiles('#files',['Tracks','Rhythm'].map(x=>'/tmp/minimidi-circuit/'+x+'.zip'))
 await wait(()=>queue.length===47)
 assert.deepEqual(await p.locator('optgroup').evaluateAll(gs=>gs.map(g=>g.children.length)),[16,7,8,16])
 await p.selectOption('#project','31')
 await p.click('#prev')
 assert.equal(await p.evaluate(()=>idx),30)
 await p.click('#next')
 await p.click('#stop')
 assert(await p.evaluate(()=>idx===31&&!source))
 await p.evaluate(()=>{
   window.rows=[]
   const begin=AudioBufferSourceNode.prototype.start
   const prep=prepare
   prepare=function(...args){
     const t=performance.now(), r=prep(...args)
     const ms=performance.now()-t
     let peak=0
     for(const v of r.b.getChannelData(0))peak=Math.max(peak,Math.abs(v))
     rows.push({idx,name:cur.name,frames:r.b.length,peak,ms,...r.stats})
     return r
   }
   AudioBufferSourceNode.prototype.start=function(){begin.call(this,0,0,.052)}
   setInterval(()=>{if(source&&rows.length&&+$('position').value>0)rows.at(-1).advanced=true},8)
 })
 await p.click('#all')
 await wait(()=>$('status').textContent==='Queue complete',null,{timeout:300000})
 const data=await p.evaluate(()=>({rows,muted:gain.gain.value===0,heap:performance.memory.usedJSHeapSize,wasm:clock.memory.buffer.byteLength+voice.memory.buffer.byteLength}))
 fs.writeFileSync('scenes.json',JSON.stringify(data))
 assert(data.muted&&data.rows.length===445)
 assert.deepEqual(requests,[])
 const gold=fs.readFileSync('../R198/audit.jsonl','utf8').trim().split('\n').map(s=>JSON.parse(s))
 for(let i=0;i<47;i++){
   const rows=data.rows.filter(r=>r.idx===i),sum=k=>rows.reduce((s,r)=>s+r[k],0)
   const ref=gold.find(r=>r.path.endsWith(rows[0].name)||rows[0].name.includes(r.path))
   console.log(i,rows[0].name,rows.length,sum('frames'),sum('conflicts'),rows.some(r=>r.advanced))
   assert(rows.every(r=>r.peak>0)&&rows.some(r=>r.advanced))
 }
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
