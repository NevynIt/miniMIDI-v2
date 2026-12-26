from pathlib import Path
src=Path('android/touch-test.cjs').read_text().replace("require('playwright-core')","require('playwright')").replace("'--no-sandbox'","'--mute-audio','--disable-audio-input','--disable-audio-output','--disable-background-networking'").replace("+'/assets/index.html'","+'/android/assets/index.html'")
a=src.index(' const click=')
src=src[:a]+"""
 await page.addScriptTag({path:'player.js'});
 const read=name=>require('fs').readFileSync(name).toString('base64');
 await page.evaluate(async data=>{
   const decode=v=>Uint8Array.from(atob(v),c=>c.charCodeAt(0));
   const make=window.Crossing;
   const x=await make({wasmBinary:decode(data[0])});
   const push=encoded=>{const b=decode(encoded);const p=x._buffer(b.length);x.HEAPU8.set(b,p)};
   for(let i=0;i<2;i++){push(data[i+1]);if(!x._install(i))throw Error('bank')}
   push(data[3]);if(!x._loadProject())throw Error('project')
   x._cmd(0,1,0,0);
   window.misses=[];
   api.act=(...a)=>{calls.push(a);if(!x._cmd(...a))misses.push(a);x._render()};
   api.snapshot=()=>{
     const p=x._buffer(2048);x._view(p,p+1500,0);
     return JSON.stringify([Array.from(x.HEAP32.slice(p/4,p/4+352)),
       btoa(String.fromCharCode(...x.HEAPU8.slice(p+1500,p+1793))),0,0,'','',false])
   };
 },['player.wasm','pack/Pocket.pcm','pack/GM/TimGM6mb.sf2','pack/Crossing.mmp'].map(read));
 await page.waitForTimeout(200);
"""+src[a:]
src=src.replace("assert.deepEqual(errors,[]);","assert.deepEqual(errors,[]);assert.deepEqual(await page.evaluate(()=>misses),[]);").replace("Chromium mock bridge","Chromium WASM (file picker and service mocked)")
Path('touch.cjs').write_text(src)
# The offline test document opts in to WASM. The shipped Android CSP stays intact.
doc=Path('android/assets/index.html').read_text()
Path('fixture.html').write_text(doc.replace("script-src 'unsafe-inline'", "script-src 'unsafe-inline' 'wasm-unsafe-eval'"))
Path('touch.cjs').write_text(src.replace('/android/assets/index.html','/fixture.html'))
