// Run against the complete Pocket page, with loopback HTTP and fake MIDI ports.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const http=require('node:http');
const html=fs.readFileSync('web/index.html');
const server=http.createServer((req,res)=>{
  res.setHeader('content-type','text/html');
  res.end(req.url==='/minimidi'?'Labs test index':html);
});
(async()=>{
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  const base='http://127.0.0.1:'+server.address().port;
  const url=base+'/minimidi/apc-emulator/p85-wrap/';
  const browser=await chromium.launch();
  try {
    const page=await browser.newPage({viewport:{width:1080,height:940}});
    const errors=[];
    page.on('pageerror',err=>errors.push(err.message));
    page.setDefaultTimeout(5000);
    await page.addInitScript(()=>{
      window.sent=[];
      const input={id:'Keys A',name:'Test keys',state:'connected'};
      const other={id:'Keys B',name:'Other keys',state:'connected'};
      const output={id:'out',name:'Test out',state:'connected',send:m=>sent.push(m)};
      window.mock={inputs:new Map([[input.id,input],[other.id,other]]),outputs:new Map([['out',output]])};
      Object.defineProperty(navigator,'requestMIDIAccess',{value:async()=>mock});
      window.inject=(...bytes)=>input.onmidimessage({data:new Uint8Array(bytes)});
    });
    async function until(fn){
      for(let i=0;i<160;i++) {
        if(await page.evaluate(fn)) return;
        await page.waitForTimeout(25);
      }
      throw Error("Timeout waiting for "+fn);
    }
    const text=sel=>page.locator(sel).textContent();
    const click=sel=>page.locator(sel).click();
    const key=n=>'.piano button[value="'+n+'"]';
    const number=async(name,value)=>{
      const elem=page.locator('#wrap [name="'+name+'"]');
      await elem.fill(String(value));
      await elem.press('Tab');
    };
    await page.goto(url);
    assert.ok(await page.isVisible('#wrap'));
    await click('#sound');
    await until(()=>active && node && ac.state==='running');
    // Capture analyser samples directly from the shared stereo worklet.
    await page.evaluate(()=>{
      window.analyser=ac.createAnalyser();
      analyser.fftSize=4096;
      node.connect(analyser);
      window.peak=()=>{
        const pcm=new Float32Array(analyser.fftSize);
        analyser.getFloatTimeDomainData(pcm);
        return Math.max(...pcm.map(Math.abs));
      };
    });
    const peaks=[];
    for(const n of [48,64]) {
      await page.focus(key(n));
      await page.keyboard.down('Space');
      await until(()=>peak()>0.002);
      peaks.push(await page.evaluate(()=>peak()));
      await page.keyboard.up('Space');
      await until(()=>peak()<0.0002);
    }
    await click('[data-jump="0"]');
    await click('#wh'); await click(key(22)); await click(key(24));await click(key(22));
    assert.match(await text(key(24)),/✓/);
    await click('[data-jump="2"]');
    await click('#wh'); await click(key(83));await click(key(84));await click(key(83));
    assert.match(await text('#wleft'),/D♭/);
    await click(key(77));
    assert.match(await text('#wleft strong'),/Reed/);
    await click(key(24));assert.match(await text('#wleft strong'),/Bass/);
    await click('[data-cmd="Beat 1"]');
    await until(()=>peak()>0.002);
    peaks.push(await page.evaluate(()=>peak()));
    await click('#stop');assert.equal(await page.getAttribute('[data-cmd="Beat 1"]','aria-pressed'),'false');
    await click('[data-cmd="Click"]');
    await until(()=>peak()>0.002);
    await click('#wr');
    await until(()=>peak()<0.0002);
    await click('#wrap details:nth-of-type(2) summary');
    await click('#wm');await page.selectOption('#wi','Keys A');
    await click('[name=enabled]');
    await page.selectOption('#wout','out');
    await page.evaluate(()=>{
      inject(176,67,127);
      inject(144,72,100); inject(144,86,100); inject(128,86,0); inject(128,72,0);
      inject(144,48,100); inject(176,64,127);
    });
    await page.selectOption('#wi','Keys B');
    assert.deepEqual(await page.evaluate(()=>sent.slice(-4)),[[144,48,100],[176,64,127],[128,48,0],[176,64,0]]);
    assert.equal(await page.isChecked('[name=enabled]'),false);
    await number('count',25);await number('first',48);await number('pedals',0);
    assert.equal(await page.locator('.piano button').count(),25);
    await page.selectOption('#wi','Keys A');
    assert.equal(await page.isChecked('[name=enabled]'),true);
    assert.equal(await page.locator('.piano button').count(),88);
    await page.evaluate(()=>{inject(144,48,90);window.dispatchEvent(new Event('blur'));});
    assert.deepEqual(await page.evaluate(()=>sent.slice(-2)),[[144,48,90],[128,48,0]]);
    await page.evaluate(()=>{inject(144,48,90);mock.inputs.get('Keys A').state='disconnected';mock.onstatechange();});
    assert.deepEqual(await page.evaluate(()=>sent.slice(-2)),[[144,48,90],[128,48,0]]);
    await page.selectOption('#wi','Keys B');
    assert.equal(await page.locator('.piano button').count(),25);
    await page.fill('#wname','Studio');await click('#wprofile');
    await number('count',49);await page.reload();
    await click('#wrap details:nth-of-type(2) summary');
    await page.fill('#wname','Studio');await click('#wprofile');
    assert.equal(await page.locator('.piano button').count(),49);
    for(const width of [320,390,768,1280]){
      await page.setViewportSize({width,height:844});
      await click('[data-jump="3"]');
      assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'overflow '+width);
    }
    await click('#logo svg');assert.equal(page.url(),base+'/minimidi');
    await page.goto(url);await page.press('#logo','Enter');assert.equal(page.url(),base+'/minimidi');
    // Use Pocket's native JavaScript contract without invoking an Android device.
    const native=await browser.newPage();
    native.on('pageerror',err=>errors.push(err.message));
    await native.addInitScript(()=>{
      window.calls=[];
      window.Pocket={load:()=>true,ready:()=>wrapDevice('1234:abcd','Piano'),wrap:b=>calls.push(b)};
    });
    await native.goto(url);
    await native.evaluate(()=>document.querySelector('[name=enabled]').click());
    await native.reload();
    assert.equal(await native.evaluate(()=>calls.at(-1)),true);
    assert.deepEqual(errors,[]);
    console.log('Pocket integration, profiles, MIDI lifecycle, desktop/mobile, index links and mock USB bridge passed');
    console.log('Analyser peaks for bass, reed, loop:',peaks.map(x=>x.toFixed(4)).join(', '));
  } finally {await browser.close();}
})().finally(()=>server.close());
