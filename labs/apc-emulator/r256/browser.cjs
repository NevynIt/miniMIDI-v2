const {chromium}=require('playwright'),assert=require('node:assert/strict');
(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output']});
 try{
 for(const width of [375,1280]){
  const page=await b.newPage({viewport:{width,height:900}});
  const errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  page.setDefaultTimeout(4000);
  await page.goto(process.argv[2]);
  await page.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('Ready'));
  const click=s=>page.locator(s).click();
  const pad=n=>click('.pad[data-note="'+n+'"]');
  const lamp=n=>page.evaluate(n=>document.querySelector('apc-key-25').led(n)?.color??0,n);
  const status=async re=>assert.match(await page.textContent('#status'),re);
  await page.evaluate(()=>{
   window.events=[];
   document.querySelector('apc-key-25').addEventListener('midioutput',e=>events.push(e.detail.cable));
  });
  await pad(32);await status(/Queued.*revision 0/);assert.equal(await lamp(32),0);
  await click('#sound');
  await click('.key[data-index="0"]');await status(/revision 0/);
  assert.match(await page.textContent('#log'),/keys 0/);
  await click('#apply');await status(/Applied.*revision 1/);assert.equal(await lamp(32),'#FF0000');
  assert.deepEqual(await page.evaluate(()=>events),[1,1,0,0]);
  await click('#sound');assert.equal(await page.textContent('#sound'),'Enable sound');
  await click('#lock');await pad(32);await click('#apply');
  await status(/Refused.*revision 1/);assert.equal(await lamp(32),'#FF0000');
  await click('#reset');await click('#other');await pad(33);await click('#apply');await click('#apply');
  await status(/Stale.*revision 1/);assert.equal(await lamp(33),0);assert.equal(await lamp(32),'#FF0000');
  await click('#auto');
  await page.locator('.knob[data-cc="48"]').press('ArrowRight');
  assert.match(await page.textContent('#levels'),/Levels +67/);
  await click('#reset');await click('#auto');
  for(let n=0;n<40;n++){await pad(n);assert(await lamp(n))}
  await status(/revision 40.*dropped 0/);
  assert.equal(await page.getAttribute('.brand','href'),'/minimidi');
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  assert.deepEqual(errors,[]);
  console.log(width,'px: all 40 pads, independent keys, muted preview, no LED echo, refusal, stale client, K1 and reset passed');
  await page.close();
 }
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
