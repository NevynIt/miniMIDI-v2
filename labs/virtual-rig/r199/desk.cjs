const {chromium}=require('playwright'),assert=require('node:assert/strict')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input']})
 try{
 const p=await b.newPage()
 await p.addInitScript(()=>{window.AudioContext=class extends AudioContext{constructor(){super({sinkId:{type:'none'}})}}})
 p.setDefaultTimeout(5000)
 p.on('pageerror',e=>console.error(e.message))
 const root='http://127.0.0.1:8106/minimidi/virtual-rig/r199/'
 await p.goto(root)
 const ports={'usb-descriptors':8111,'virtual-rig':8106,'patchbay':8109,'apc-emulator':8103,'mmedia':8107,'object-store':8105,'sequencer':8110}
 for(const link of await p.locator('nav a').evaluateAll(a=>a.map(e=>e.getAttribute('href')))){
 const url=link.replace(/^\/minimidi\/([^/]+)\//,(_,name)=>'http://127.0.0.1:'+ports[name]+'/')
 const res=await p.request.get(new URL(url,root).href)
 assert(res.ok());console.log(link,res.status())
 }
 assert.equal(await p.locator('tr').count(),48)
 await p.click('[data-sound]')
 await p.click('#play')
 await p.waitForSelector('#stats[data-peak]')
 assert(+await p.getAttribute('#stats','data-peak')>0)
 await p.click('#stop')
 await p.click('a[href="patch.html"]')
 assert.equal(await p.textContent('#sound'),'Mute sound')
 await p.click('#play');await p.click('#sound')
 assert(await p.evaluate(()=>!node))
 for(const kind of ['Tracks','Rhythm']){
 const wait=p.waitForEvent('filechooser')
 await p.click('#file')
 await (await wait).setFiles('/tmp/minimidi-circuit/'+kind+'.zip')
 if(kind==='Tracks'){
 await p.waitForSelector('#bank option:nth-child(32)',{state:'attached'})
 const counts=await p.evaluate(()=>Array.from($('bank').options,o=>{$('bank').value=o.value;$('bank').onchange();return $('slot').length}))
 assert.equal(counts.reduce((a,b)=>a+b),245)
 console.log('Tracks',counts.length,245)
 }else{
 await p.locator('#report').filter({hasText:'Rhythm uses samples'}).waitFor()
 console.log(await p.innerText('#report'))
 }
 }
 await p.setInputFiles('#file','../R194/example.cpb')
 await p.locator('#slot option').filter({hasText:'Copper'}).waitFor({state:'attached'})
 await p.goto('file://'+require('path').resolve('../R194/index.html'))
 for(const kind of ['Tracks','Rhythm']){
 await p.setInputFiles('#file','/tmp/minimidi-circuit/'+kind+'.zip')
 console.log('R194',kind,await p.locator('#slot option').count(),await p.innerText('#report'))
 }
 }finally{await b.close()}
})()
