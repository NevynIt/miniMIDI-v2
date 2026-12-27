const {chromium}=require('playwright'),assert=require('node:assert'),fs=require('fs')
;(async()=>{
let b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--no-sandbox']})
try{
let p=await b.newPage({offline:true})
await p.goto(require('url').pathToFileURL(process.cwd()+'/index.html').href)
assert(await p.evaluate(()=>!ctx&&!on&&pcm.length===96000))
await p.click('#sound');await p.click('#play')
assert(await p.evaluate(()=>node!==null))
await p.click('#sound')
assert(await p.evaluate(()=>!on&&!node))
await p.setInputFiles('#file','example.cpb')
await p.selectOption('#macro',{index:1})
await p.evaluate(()=>{$('knob').value=0;render()})
assert(await p.evaluate(()=>pcm.some(Boolean)))
console.log('Muted Chromium passed')
}finally{await b.close()}
})()
