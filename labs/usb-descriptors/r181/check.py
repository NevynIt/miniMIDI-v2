import sys
from pathlib import Path

a, d = map(Path, sys.argv[1:])
src = (a / "touch.cjs").read_text()
s = (
    src[: src.index(" await page.addInitScript")]
    + """
 await page.addInitScript(()=>{
   window.calls=[];window.misses=[];window.confirm=()=>true;
   window.AudioContext=class extends window.AudioContext{constructor(o){super({...o,sinkId:{type:'none'}})}};
   const input={name:'virtual keys',id:'keys',state:'connected'};
   window.sent=[];window.fake={inputs:new Map([['keys',input]]),outputs:new Map([['out',{id:'out',name:'test',send:a=>sent.push([...a])}]])};
   navigator.requestMIDIAccess=async()=>fake;
   Object.defineProperty(navigator,'serial',{value:{}});
 });
 page.on('pageerror',e=>console.log(e.message));
 await page.context().setOffline(true);
 await page.goto(require('url').pathToFileURL(process.argv[2]+'/Studio.html').href);
 async function ready(){await page.waitForSelector('#picks button',{state:'attached',timeout:15000});await page.waitForTimeout(300)}
 await ready();
 await page.evaluate(()=>{
   for(const k of ['act','file','sound']){
     const f=Crossing[k].bind(Crossing);
     Crossing[k]=(...args)=>{calls.push(k==='act'?args:[k==='sound'?'service':k,...args]);const r=f(...args);if(r===false)misses.push(args);return r}
   }
 });
"""
    + src[src.index(" const click=") :]
)
s = s.replace(
    "await click('#shutdown');",
    Path("r181/extra.js").read_text() + "\n await click('#shutdown');",
)
s = s.replace(
    "assert.ok((await take()).some(a=>a[0]==='service'&&!a[1]));",
    "await page.waitForTimeout(150);assert.equal((await state())[1],0);",
)
s = s.replace(
    "Chromium WASM (file picker and service mocked)", "Studio 1.5 packaged UI"
)
Path("build/r181/test.cjs").write_text(s)
