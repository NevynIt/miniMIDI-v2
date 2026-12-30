// Offline rack authoring and playback, using an isolated input and no MIDI outputs.
const assert=require('node:assert/strict');
const {chromium}=require('playwright');
const url=process.env.STANDARD_URL||new URL('standard/',process.env.APC_URL||'http://127.0.0.1:8103/').href;
(async()=>{
  const browser=await chromium.launch({args:['--no-sandbox']});
  try{
    const page=await browser.newPage({viewport:{width:1360,height:940}});
    const errors=[];
    page.setDefaultTimeout(4000);
    page.on('pageerror',err=>errors.push(err.message));
    page.on('response',resp=>{if(resp.status()>=400) errors.push(resp.url())});
    await page.addInitScript(()=>{
      const keys={id:'keys',name:'Lab keyboard',state:'connected',open:async()=>{},close:async()=>{}};
      navigator.requestMIDIAccess=async()=>({inputs:new Map([['keys',keys]])});
      window.send=(...bytes)=>keys.onmidimessage({data:new Uint8Array(bytes)});
      const connect=AudioNode.prototype.connect;
      AudioNode.prototype.connect=function(node,...args){
        if(node===this.context.destination){
          window.probe=this.context.createAnalyser();
          connect.call(this,window.probe);
        }
        return connect.call(this,node,...args);
      };
      window.peak=()=>{
        const samples=new Float32Array(probe.fftSize);
        probe.getFloatTimeDomainData(samples);
        return Math.max(...samples.map(Math.abs));
      };
    });
    const check=fn=>page.evaluate(fn);
    const click=sel=>page.locator(sel).click();
    const cmd=key=>click('[data-rack="'+key+'"]');
    const pad=n=>click('[data-pad="'+(n-1)+'"]');
    const node=n=>click('[data-node="n'+n+'"]');
    const field=key=>page.locator('[data-field="'+key+'"]');
    const select=(key,v)=>field(key).selectOption(String(v));
    const enter=async(key,v)=>{await field(key).fill(String(v));await field(key).press('Tab')};
    const tab=t=>cmd('tab:'+t);
    const rack=()=>check(()=>studio.projection().rack);
    const audio=()=>page.waitForFunction(()=>peak()>.001);
    const quiet=()=>page.waitForFunction(()=>peak()===0);
    const download=async key=>{
      const wait=page.waitForEvent('download');await cmd(key);
      const file=await wait;
      return require('fs').readFileSync(await file.path(),'utf8');
    };
    await page.goto(url+'?graph=1');
    const original=await check(()=>rack);
    await click('#editRack');
    assert.equal(await check(()=>studio.active&&!engine.sounding()),true);
    assert.equal((await rack()).nodes.filter(n=>n.module.startsWith('sound.')).length,3);
    await cmd('leave');
    assert.deepEqual(await check(()=>rack),original);
    // Convert the live plans, including insert echo aliases and explicit Returns.
    assert.equal(await check(()=>{
      const previous=[rack,song];
      try{
        for(let i=0;i<examples.length;i++){
          ({rack,song}=makeExample(i));rebuild();
          const g=rackGraph(true,false),r=RackModel.capture(g);
          const p=RackModel.compile(r);
          if(p.nodes.size!==g.nodes.length||p.edges.filter(e=>e.type!=='command').length!==g.edges.length) return false;
        }
        return true;
      }finally{[rack,song]=previous;rebuild()}
    }),true);
    console.log('Working copy and eight preset conversions OK');

    await page.goto(url+'?studio=split');
    assert.equal(await check(()=>studio.plan.nodes.size),10);
    assert.equal(await check(()=>studio.plan.nodes.get('n7').params.cutoff),2340);
    await click('#sound');await click('#connect');
    await check(()=>send(0x90,72,100));await audio();
    await pad(3);await quiet(); // Cable off, held note remains on the instrument.
    await pad(3);await audio();
    await pad(1);await quiet();
    await pad(1);await audio();
    await pad(10);
    assert.equal((await rack()).nodes[3].module,'sound.flute');
    await check(()=>send(0x80,72,0));await quiet();
    await check(()=>send(0x90,48,100));await audio();await pad(3);await audio();
    await check(()=>send(0x80,48,0));await quiet();
    await pad(3);
    await click('#chord');assert.match(await page.locator('#rackMeter').innerText(),/C4.*E4.*G4.*B4/);
    await click('#panic');await quiet();
    await node(5);
    assert.deepEqual(await check(()=>studio.plan.nodes.get('n5').inputs),{notes:'midi',signal:'audio',depth:'parameter'});
    await node(9);await cmd('learn');await check(()=>send(0xb2,21,127));
    assert.deepEqual(await check(()=>[studio.plan.nodes.get('n9').channel,studio.plan.nodes.get('n9').cc,studio.plan.nodes.get('n7').params.cutoff]),[3,21,4550]);
    await check(()=>send(0xb3,21,0));
    assert.equal(await check(()=>studio.plan.nodes.get('n7').params.cutoff),4550);
    await check(()=>send(0xb2,21,0));
    assert.equal(await check(()=>studio.plan.nodes.get('n7').params.cutoff),130);
    await node(10);await enter('param:b','1.5');
    assert.equal(await check(()=>studio.plan.nodes.get('n7').params.cutoff),300);
    await node(7);await page.locator('.param-range summary').first().click();await enter('high:cutoff',2400);
    await check(()=>send(0xb2,21,127));
    assert.equal(await check(()=>studio.plan.nodes.get('n7').params.cutoff),2400);
    await node(2);await cmd('cc:key');await enter('cc',22);
    await check(()=>send(0xb0,22,32));
    assert.equal(await check(()=>studio.plan.nodes.get('n2').params.key),32);
    console.log('Audible split, mixed gate, switches, typed ports, CC learn, range, math and Panic OK');

    await node(4);await select('allow','sound.organ');
    await tab('Live');
    assert.equal(await field('allow').count(),0);
    await select('program','sound.organ');
    await node(2);assert.equal(await page.locator('[data-rack="toggle"]').count(),0);
    await tab('Design');await node(4);await select('policy','fixed');
    assert.equal(await page.locator('[data-pad="0"]').isDisabled(),true);
    await cmd('undo');assert.equal(await page.locator('[data-pad="0"]').isDisabled(),false);
    await cmd('redo');await cmd('undo');
    await cmd('bind');await cmd('newPage');await enter('pageName','Lead');
    await select('mapping','select:sound.piano');await select('position',4);await cmd('applyMap');
    await pad(4);assert.equal((await rack()).nodes[3].module,'sound.piano');
    await select('mapping','knob:level');await select('position',5);await cmd('applyMap');
    await check(()=>panelEvent(176,52,127));
    assert.equal((await rack()).nodes[3].values.level,99);
    await click('#view');
    await click('apc-key-25 .scene[data-note="83"]');
    assert.match(await page.locator('#toolbar h2').innerText(),/Tone/);
    await click('apc-key-25 .pad[data-note="33"]');
    assert.equal((await rack()).nodes[6].module,'highpass');
    await click('#view');await tab('Design');
    await select('pick','c4');await select('policy','switch');await cmd('bind');await select('position',5);await cmd('applyMap');
    await pad(5);assert.equal((await rack()).cables[3].on,false);
    console.log('Allowed choices, fixed items, undo, page assignments, APC scene and knob OK');

    await tab('Files');await field('name').fill('Keyboard rig');await cmd('save');
    const saved=await rack(),yaml=await download('export');
    assert.match(yaml,/format: miniMIDI.rack/);
    await cmd('empty');assert.equal((await rack()).nodes.length,0);
    await tab('Files');await cmd('load');assert.deepEqual(await rack(),saved);
    await tab('Files');await cmd('example');await tab('Files');
    const upload=content=>page.locator('#rackUpload').setInputFiles({name:'rack.yaml',mimeType:'application/yaml',buffer:Buffer.from(content)});
    await upload(yaml);await page.waitForFunction(()=>studio.name==='Keyboard rig');
    assert.deepEqual(await rack(),saved);
    await tab('Files');await upload(yaml.replace('version: 1','version: 99'));
    await page.locator('#rackNotice.error').waitFor();
    assert.deepEqual(await rack(),saved);
    await tab('Firmware');
    const manifest=await download('manifest');
    assert.match(manifest,/format: miniMIDI.rack-requirements/);
    assert.deepEqual(await page.evaluate(text=>rackYaml.load(text).rack,manifest),saved);
    console.log('Named save, YAML export and reload, failed import isolation and firmware requirements OK');

    await tab('Design');await click('[data-cable="c8"]');await select('insert','drive');
    assert.equal((await rack()).nodes.at(-1).module,'drive');
    await cmd('undo');assert.deepEqual(await rack(),saved);
    await cmd('add');await page.click('.moduleGrid + details summary');await select('newModule','audioOut');await cmd('create');
    const newest=(await rack()).nodes.at(-1);
    await node(7);await cmd('outgoing:out');await click('[data-node="'+newest.id+'"]');await cmd('wire');
    assert.equal((await rack()).cables.at(-1).to,newest.id);
    await cmd('remove');assert.equal((await rack()).cables.length,saved.cables.length);
    await node(10);await cmd('outgoing:value');await select('inlet','n10:b');await cmd('wire');
    assert.match(await page.locator('#rackNotice').innerText(),/delay line/);
    assert.equal((await rack()).cables.length,saved.cables.length);
    await cmd('cancel');
    const rejected=await check(()=>{
      const M=RackModel;
      return [
        r=>M.wire(r,'n4','sound','n2','in'),
        r=>M.wire(r,'n9','value','n7','cutoff'),
        r=>r.nodes[3].choices.push('lowpass'),
        r=>r.pages[0].controls[0].target='missing',
        r=>{const t=M.add(r,'tdmMidi');M.wire(r,'n1','keys',t.id,'write');M.wire(r,'n2','high',t.id,'write')}
      ].map(bad=>{const r=M.example();bad(r);try{M.compile(r);return false}catch{return true}});
    });
    assert.ok(rejected.every(Boolean));
    for(const width of [320,390,768,1280]){
      await page.setViewportSize({width,height:860});
      for(const name of ['Design','Live','Pages','Firmware','Files']){
        await tab(name);
        assert.equal(await check(()=>document.documentElement.scrollWidth),width,name+' width '+width);
      }
    }
    await tab('Files');await cmd('empty');
    for(const key of ['surface','sound.organ','audioOut']){
      await cmd('add');await page.click('.moduleGrid + details summary');await select('newModule',key);await cmd('create');
    }
    await node(1);await cmd('outgoing:keys');await node(2);await cmd('wire');
    await node(2);await cmd('outgoing:sound');await node(3);await cmd('wire');
    await click('#chord');await audio();
    assert.equal(await check(()=>studio.projection().review.length),0);
    await click('#panic');await quiet();
    assert.deepEqual(errors,[]);
    console.log('Insert, wire, invalid loops, competing writers, bad mappings and responsive layout OK');
  }finally{await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1});
