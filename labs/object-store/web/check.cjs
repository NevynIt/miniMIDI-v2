// Run against the local server. Emulate the proxy stripping /minimidi/object-store/.
// No public requests, media permissions, playback, device API or host side effects.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const os=require('node:os');
const {execFileSync}=require('node:child_process');
const {pathToFileURL}=require('node:url');
const server='http://127.0.0.1:8105';
const prefix='https://lab.invalid/minimidi/object-store/';
process.chdir(__dirname);

async function downloads(p,button){
  const [dl]=await Promise.all([p.waitForEvent('download'),p.locator(button).click()]);
  return fs.readFileSync(await dl.path());
}
async function fit(p,width){
  await p.setViewportSize({width,height:840});
  await p.evaluate(()=>document.fonts.ready);
  const clipped=await p.evaluate(()=>[...document.querySelectorAll('body,header,.grid,.metrics,.transport,.setup,.plot,.scrub,fieldset,.stat,#files button,.cap')]
    .filter(x=>x.offsetWidth && x.scrollWidth>x.clientWidth+1).map(x=>[x.className,x.tagName,x.scrollWidth,x.clientWidth]));
  assert.deepEqual(clipped,[],String(width));
}
(async()=>{
  const browser=await chromium.launch({args:['--disable-audio-output','--mute-audio']});
  const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'object-store-'));
  try{
    const p=await browser.newPage({viewport:{width:1366,height:900},permissions:[]});
    const errors=[];
    p.setDefaultTimeout(4500);
    p.on('pageerror',e=>errors.push(e.message));
    p.on('console',m=>{if(m.type()==='error')errors.push(m.text())});
    await p.addInitScript(()=>{
      for(const n of ['Audio','AudioContext','webkitAudioContext'])Object.defineProperty(window,n,{value:undefined});
      for(const n of ['mediaDevices','usb','serial','requestMIDIAccess'])Object.defineProperty(navigator,n,{value:undefined});
      HTMLMediaElement.prototype.play=()=>Promise.reject(Error('media disabled'));
    });
    await p.route('**/*',async r=>{
      const url=r.request().url();
      if(url===prefix || url===prefix+'mark.svg'){
        const response=await p.request.get(server+'/'+url.slice(prefix.length));
        return r.fulfill({response});
      }
      if(url==='https://lab.invalid/minimidi')return r.fulfill({body:'Labs index',contentType:'text/html'});
      if(url.startsWith('file:')||url.startsWith('blob:'))return r.continue();
      errors.push(url);return r.abort();
    });
    const text=sel=>p.locator(sel).innerText();
    await p.goto(prefix);
    await p.waitForSelector('#meters .meter');
    const matrix=fs.readFileSync('../r13/buffers.csv','utf8').trim().split('\n').slice(1).map(r=>r.split(','));
    const parity=await p.evaluate(matrix=>{
      const errors=[];
      for(const [src,n,width,pitch,kib,demand,ok,elapsed,low,avg,count,miss,first] of matrix){
        durations.set(data.sd[src+n]);
        const got=readResult(engine.replay(+n,48000*width*pitch,+kib));
        const want=[+ok,+low,+avg,+count,+miss,first?+first:-1,+elapsed];
        got[0]=Number(got[0]>=+demand);
        if(!got.every((x,i)=>Math.abs(x-want[i])<=.0051))errors.push([src,n,width,pitch,kib,got,want]);
      }
      update();
      return errors;
    },matrix);
    assert.equal(matrix.length,240);assert.deepEqual(parity,[]);
    const sizes=[320,375,390,430,620,640,810,841,1024,1280,1440];
    for(const w of sizes){
      await fit(p,w);
      await p.click('#next');assert.equal(await p.inputValue('#position'),'463');
      await p.click('#reset');assert.equal(await p.inputValue('#position'),'462');
    }
    assert.equal(await text('#status'),'Stable');
    assert.match(await text('#numbers'),/3.21/);
    await p.click('#help');await p.waitForSelector('dialog[open]');
    await p.keyboard.press('Escape');
    await p.click('#slow');assert.equal(await p.inputValue('#position'),'927');
    await p.click('#next');assert.equal(await p.inputValue('#position'),'928');
    await p.click('#graph',{position:{x:1,y:5}});
    assert.ok(Number(await p.inputValue('#position'))<5);
    await p.click('#run');await p.waitForTimeout(200);await p.click('#run');
    assert.ok(Number(await p.inputValue('#position'))>5);
    await p.locator('#position').press('End');await p.click('#next');
    assert.equal(await p.inputValue('#position'),'1');
    await p.check('#buffers [value="4"]');assert.equal(await text('#numbers .stat:last-child strong'),'4');
    await p.click('#challenge');assert.match(await text('#numbers'),/1,000/);
    await p.click('#challenge');assert.equal(await text('#status'),'Stable');
    await p.selectOption('#source','sf2');await p.selectOption('#depth','6');
    assert.equal(await text('#status'),'Underruns');
    await p.click('#ticks button[value="100"]');
    await p.locator('#pitch').press('ArrowRight');assert.equal(await text('#rate'),'1.05×');
    await p.click('#reset');assert.equal(await text('#status'),'Stable');
    assert.equal((await downloads(p,'#export')).toString(),fs.readFileSync('../r13/trace.csv','utf8').split('\n')
      .filter(x=>x.startsWith('source,')||x.startsWith('wav,8,')).join('\n')+'\n');
    await p.click('#linkUSB');await p.waitForSelector('#files button');
    for(const w of sizes){
      await fit(p,w);
      await p.click('#usbReset');await p.waitForSelector('#files button');
      assert.equal(await p.locator('#files button').count(),6);
    }
    for(const v of [1,2]){
      await p.check('#versions [value="'+v+'"]');
      await p.waitForFunction(v=>document.querySelector('#checked').textContent.startsWith('v'+v),v);
      const csv=await downloads(p,'#export');
      const key=v===1?'v1':'new';
      assert.equal(csv.toString(),fs.readFileSync('../r34/usb/reads.csv','utf8').split('\n')
        .filter(x=>x.startsWith('case,')||x.startsWith(key+',')).join('\n')+'\n');
      fs.writeFileSync(path.join(tmp,'v'+v+'.zip'),await downloads(p,'#getKit'));
      await p.getByRole('button',{name:'Inspect START.HTM'}).click();
      assert.match(await text('#contents'),v===1?/miniMIDI Studio/:/miniMIDI USB v2/);
      await p.click('#closeFile');
      await p.getByRole('button',{name:'Inspect QUIET.LUA'}).click();
      assert.match(await text('#contents'),/mm.studio.get/);await p.keyboard.press('Escape');
      for(const mode of [1,2,3]){
        await p.selectOption('#fault',String(mode));
        await p.waitForSelector('#files p');assert.equal(await p.locator('#files button').count(),0);
        assert.ok(await p.isDisabled('#getKit'));
        assert.match(await text('#answer'),/20 after failure/);
        if(mode===3)assert.match(await text('#answer'),/40 reads/);
      }
      await p.click('#usbReset');await p.waitForSelector('#files button');
    }
    execFileSync('python3',['-c',`import hashlib, sys, struct, zipfile, zlib
from pathlib import Path
for v, row in enumerate(Path('../r34/usb/wire.sha256').read_text().splitlines(),1):
 with zipfile.ZipFile(Path(sys.argv[1])/f'v{v}.zip') as z:
  assert not z.testzip() and len(z.namelist())==6
  wire=bytearray()
  for name in z.namelist():
   data=z.read(name)
   for i in range(0,len(data),2048):
    b=data[i:i+2048]
    wire+=struct.pack('<H',len(b))+b
   wire+=struct.pack('<HI',0,zlib.crc32(data))
  assert hashlib.sha256(wire).hexdigest()==row.split()[0]`,tmp]);
    await p.selectOption('#fault','2');await p.click('#linkSD');await p.click('#linkUSB');
    await p.waitForSelector('#files p');
    await p.locator('.brand').focus();await p.keyboard.press('Enter');
    await p.waitForURL('https://lab.invalid/minimidi');
    await p.goto(prefix+'#studio');await p.waitForSelector('#files button');
    await p.click('.brand img');await p.waitForURL('https://lab.invalid/minimidi');
    await p.context().setOffline(true);
    await p.goto(pathToFileURL(path.resolve('build/Object-Store.html')).href);
    await fit(p,390);await p.click('#linkUSB');await p.waitForSelector('#files button');
    assert.deepEqual(errors,[]);
    console.log('Passed 240 replay cases, both trace exports and kit hashes, faults, recovery, navigation, controls, offline and '+sizes.length+' widths.');
  }finally{await browser.close();fs.rmSync(tmp,{recursive:true,force:true})}
})().catch(e=>{console.error(e);process.exitCode=1});
