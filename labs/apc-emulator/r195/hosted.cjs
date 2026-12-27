const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const {join}=require('node:path');
(async()=>{
 const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output']});
 const dir=fs.mkdtempSync('/tmp/pack195-');
 try{
  fs.mkdirSync(join(dir,'Sessions'));
  fs.copyFileSync('/mnt/data/Circuit/R189/synthetic.ncs',join(dir,'Sessions','00_SESSION.ncs'));
  const ctx=await browser.newContext();const page=await ctx.newPage();
  const requests=[],errors=[];
  page.on('request',req=>requests.push(req.url()));
  page.on('pageerror',e=>errors.push(e.message));
  page.setDefaultTimeout(4000);
  await page.addInitScript(()=>{
    window.mock={id:'usb-test',name:'Rhythm',state:'connected'};
    window.calls=0;
    Object.defineProperty(navigator,'requestMIDIAccess',{value:async options=>{
      if(options.sysex!==false)throw Error('sysex');
      window.calls++;
      return window.access={inputs:new Map([[mock.id,mock]])};
    }});
  });
  const url=process.argv[2];
  await page.goto(url);
  await page.waitForSelector('#grid button');
  assert.equal(await page.getAttribute('.brand','href'),'/minimidi');
  assert.equal(await page.evaluate(()=>calls),0);
  await page.setInputFiles('#folder',dir);
  await page.click('#load');
  await page.waitForFunction(()=>document.querySelector('#result').textContent.startsWith('Rhythm'));
  await page.click('#permit');
  await page.selectOption('#device','usb-test');
  await page.evaluate(()=>{
    for(const data of [[250],[144,71,110],[176,25,11]])mock.onmidimessage({data:new Uint8Array(data)});
  });
  assert.match(await page.textContent('#head'),/1 gates/);
  assert.match(await page.textContent('#state'),/Drive 11/);
  await page.evaluate(()=>{mock.state='disconnected';access.onstatechange()});
  assert.match(await page.textContent('#head'),/Stopped.*0 gates/);
  assert.equal(await page.evaluate(()=>calls),1);
  assert.deepEqual(errors,[]);
  assert.deepEqual(requests,[url]);
  const other=await page.context().newPage();
  await other.goto(url);
  await other.waitForSelector('#grid button');
  await page.click('#sound');
  await other.waitForFunction(()=>document.querySelector('#sound').textContent==='Mute sound');
  await other.click('#sound');
  await page.waitForFunction(()=>document.querySelector('#sound').textContent==='Enable sound');
  await page.locator('.brand').focus();await page.keyboard.press('Enter');
  await page.waitForURL('**/minimidi');
  console.log(url,'hosted folder, no upload, optional mock MIDI input, disconnect, shared sound and keyboard return passed');
 }finally{fs.rmSync(dir,{recursive:true});await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
