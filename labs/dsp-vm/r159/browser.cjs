// Feed the bytes directly to Chromium. No URL, audio API or peripheral access.
const {chromium}=require('playwright')
const fs=require('node:fs'),assert=require('node:assert/strict')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--no-sandbox']})
 try {
   const page=await b.newPage({offline:true})
   const result=await page.evaluate(bytes=>{
     const x=new WebAssembly.Instance(new WebAssembly.Module(new Uint8Array(bytes))).exports
     x._initialize()
     const size=x.start()
     const pcm=new Uint8Array(48000*4)
     for(let i=0;i<48000;i+=48){
       const address=x.render(48)
       if(!address)throw Error('replay failed')
       pcm.set(new Uint8Array(x.memory.buffer,address,192),4*i)
     }
     return {size,trace:x.trace()>>>0,bytes:Array.from(pcm)}
   },Array.from(fs.readFileSync('build-r159/take.wasm')))
   assert(result.size>0)
   assert.deepEqual(Buffer.from(result.bytes),fs.readFileSync('build-r159/ref.pcm'))
   assert(fs.readFileSync('build-r159/ref.txt','utf8').includes('trace '+result.trace.toString(16)))
   console.log('Offline Chromium',b.version(),'trace',result.trace.toString(16),'exact',result.bytes.length,'bytes')
 } finally {await b.close()}
})().catch(err=>{console.error(err);process.exitCode=1})
