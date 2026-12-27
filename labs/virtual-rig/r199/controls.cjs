const {chromium}=require('playwright')
const pages=['8111/circuit/','8106/r191/','8110/circuit.html','8107/assets/recorder.html','8103/circuit/','8109/r196/','8105/?exchange','8106/r199/patch.html']
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input']})
 try{for(const path of pages){
 const p=await b.newPage()
 await p.addInitScript(()=>{window.AudioContext=class extends AudioContext{constructor(){super({sinkId:{type:'none'}})}}})
 p.on('pageerror',e=>console.log('error',e.message))
 await p.goto('http://127.0.0.1:'+path)
 await p.waitForTimeout(300)
 for(const type of ['Tracks','Rhythm','Both']){
 const id=path.startsWith('8111')||path.startsWith('8109')?'files':'file'
 if(type==='Both'&&id!=='files')continue
 if(path.startsWith('8103')||path.startsWith('8107')||path.endsWith('patch.html'))break
 await p.reload()
 const picker=p.locator('#'+id)
 const files=(type==='Both'?['Tracks','Rhythm']:[type]).map(n=>'/tmp/minimidi-circuit/'+n+'.zip')
 const wait=p.waitForEvent('filechooser',{timeout:3000})
 await p.evaluate(id=>{const el=document.getElementById(id);(el.labels[0]||el).click()},id)
 await (await wait).setFiles(files)
 await p.waitForTimeout(path.startsWith('8111')?4000:1500)
 console.log(path,type,await p.evaluate(()=>JSON.stringify({
 lists:[...document.querySelectorAll('select')].filter(e=>e.offsetWidth).map(e=>[e.id,e.length,e.options[0]?.text.slice(-30)]).slice(0,5),
 errors:document.body.innerText.split('\n').filter(l=>/failed|error|choose one|unsupported|unknown|invalid/i.test(l)).join(' ').slice(0,100)})))
 }
 await p.close()
 }}finally{await b.close()}
})()
