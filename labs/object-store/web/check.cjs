// Run against the local server. Emulate the proxy stripping /minimidi/object-store/.
// No public requests, media permissions, playback, device API or host side effects.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const os=require('node:os');
const {execFileSync}=require('node:child_process');
const {pathToFileURL}=require('node:url');
function running(){
  if(fs.lstatSync('/tmp/minimidi-watch-20261219/STOP',{throwIfNoEntry:false}))throw Error('STOP');
}
running();
const server='http://127.0.0.1:8105';
const prefix='https://lab.invalid/minimidi/object-store/';
process.chdir(__dirname);

async function downloads(p,button){
  const [dl]=await Promise.all([p.waitForEvent('download'),p.locator(button).click()]);
  return fs.readFileSync(await dl.path());
}
async function fit(p,width){
  running();
  await p.setViewportSize({width,height:840});
  await p.evaluate(()=>document.fonts.ready);
  const clipped=await p.evaluate(()=>[...document.querySelectorAll('body,header,.grid,.metrics,.transport,.setup,.plot,.scrub,fieldset,.stat,#files button,.cap,.entry,.score,.saveSetup,#findings,.tools,nav,#plan91,#night91,#compare91,#file91,.r91buttons,.wave91')]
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
    await p.click('#linkMedia');await p.waitForSelector('#mediaView');
    await p.check('#drive140 [value="1"]');
    assert.match(await text('#metrics138'),/344,932/);
    assert.match(await text('#explain138'),/333,102/);
    await p.check('#drive140 [value="0"]');
    assert.match(await text('#metrics138'),/559,729/);
    assert.match(await text('#voices140'),/Alpha USB/);
    await p.selectOption('#patch140',{index:5});
    await p.selectOption('#notes140','7');
    assert.match(await text('#voices140'), /Alpha USB · 3 of 3 passed/);
    assert.match(await text('#traffic140'), /passed 3 of 3/);
    await p.selectOption('#notes140','8');
    assert.match(await text('#voices140'), /Alpha USB · 0 of 3 passed/);
    await p.selectOption('#mode140',{index:1});
    assert.match(await text('#voices140'), /Alpha USB · 3 of 3 passed/);
    await p.selectOption('#mode140',{index:3});
    assert.equal(await p.isDisabled('#notes140'),true);
    await p.selectOption('#pages140','8');
    assert.equal(await p.isDisabled('#cue140'),true);
    await p.selectOption('#pages140','64');
    assert.equal(await p.isDisabled('#cue140'),false);
    await p.check('#cache138 [value="1"]');assert.match(await text('#metrics138'),/559,557/);
    await p.selectOption('#pattern138','4');
    assert.match(await text('#explain138'),/280,527/);
    assert(await p.isDisabled('#cache138 input[value="0"]'));
    await p.selectOption('#pattern138','5');
    await p.check('#load138 [value="0"]');assert.match(await text('#metrics138'),/547,011/);
    await p.selectOption('#pattern138','3');
    await p.selectOption('#pattern138','1');
    await p.click('#help');await p.waitForSelector('#aboutMedia:visible');await p.keyboard.press('Escape');
    for(const w of [...sizes,564,851,1161,1361])await fit(p,w);
    const tide=await downloads(p,'#kit138');
    await p.check('#volume138 [value="0"]');
    assert.match(await text('#result138'),/USB model/);
    assert.deepEqual(tide,await downloads(p,'#kit138'));
    fs.writeFileSync(path.join(tmp,'tide.zip'),tide);
    fs.writeFileSync(path.join(tmp,'logs.zip'),await downloads(p,'#export138'));
    execFileSync('python3',['-c',`import hashlib,sys,zipfile
from pathlib import Path
base=Path(sys.argv[1])
with zipfile.ZipFile(base/'tide.zip') as z:
  assert z.testzip() is None
  assert hashlib.sha256(z.read('Tide/TIDE.WAV')).hexdigest()=='8c99d1bae130bb2fad48110573ff644143e3051c73863d11e30a66dba696c1cb'
  assert hashlib.sha256(z.read('Tide/Tide.dspreset')).hexdigest()=='a78d20c1176be1aa03a6b85998d96f4dd4dfb4837244c07895957ac5ccf8fef1'
with zipfile.ZipFile(base/'logs.zip') as z:
  assert z.testzip() is None
  for f in z.namelist():
    assert f.startswith(('r138/','r140/')) and '/pi/' not in f
    assert z.read(f)==(Path('..')/f).read_bytes()
  z.extractall(base/'evidence')
import subprocess
subprocess.run([sys.executable,'-B',base/'evidence/r140/report.py'],check=True,stdout=subprocess.DEVNULL)
for name in ['summary.csv','scores.csv']:
  assert (base/'evidence/r140/results'/name).read_bytes()==(Path('../r140/results')/name).read_bytes()`,tmp]);
    await p.click('#linkBank');await p.waitForSelector('#bankView');
    assert.match(await text('#bankMetrics'),/313\.479/);
    await p.check('#bankTake [value="2"]');
    assert.match(await text('#bankMetrics'),/313\.474/);
    await p.check('#bankSize [value="1"]');
    assert.match(await text('#bankMetrics'),/1280\.028/);
    await p.check('#bankTake [value="1"]');
    assert.match(await text('#bankMetrics'),/1280\.026/);
    for(const w of [...sizes,466,851,1161,1321])await fit(p,w);
    await p.click('#help');await p.waitForSelector('#aboutBank:visible');await p.keyboard.press('Escape');
    const kit103=await downloads(p,'#bankZip');
    assert.equal(require('node:crypto').createHash('sha256').update(kit103).digest('hex'),
      'ac62309f0e3d6e567235e80166f3b8ad37a7110997cd6d7561bd43f29c6f716e');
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
    await p.goto(prefix+'#saves');
    await p.waitForSelector('#preview:enabled');
    assert.equal(await p.locator('#roll rect').count(),122);
    const status=async re=>assert.match(await text('#outcome'),re);
    const entry=name=>p.getByRole('button',{name,exact:true});
    const zip=async key=>{
      const bytes=await downloads(p,'#savedZip');
      fs.writeFileSync(path.join(tmp,key+'.zip'),bytes);
      return bytes;
    };
    const write=async(fault,replace=true)=>{
      await p.selectOption('#saveFault',String(fault));
      await p.click('#preview');
      assert.equal(await text('#accept'),replace?'Confirm replace':'Confirm save');
      await p.click('#accept');
    };
    for(const w of sizes)await fit(p,w);
    await zip('original');
    await p.fill('#saveName','..');await p.click('#preview');await status(/uppercase/);
    await p.fill('#saveName','JAZZ 91');await p.press('#saveName','Backspace');await p.press('#saveName','0');
    await p.click('#preview');await p.keyboard.press('Escape');
    assert.equal(await p.locator('.entry').count(),1);
    await write(0,false);
    await status(/Saved JAZZ 90/);
    assert.match(await text('#bootLabel'),/Built-in/);
    const renamed=await zip('renamed');
    await entry('Use JAZZ 90 at boot').click();
    await p.selectOption('#trigger','First note');
    await p.selectOption('#monitor','APC keys');
    await p.selectOption('#routing','Computer');
    await p.locator('#level').press('End');
    for(let i=0;i<28;i++)await p.locator('#level').press('ArrowLeft');
    assert.equal(await text('#gain'),'72%');
    await p.click('#preview');await p.click('#decline');
    for(const mode of [1,2,3]){
      await write(mode);
      await status(/edits are still in memory/);
      assert.equal(await text('#editState'),'Unsaved');
      assert.deepEqual(await downloads(p,'#savedZip'),renamed);
    }
    await p.click('#eject');await p.click('#preview');await status(/original card/);
    assert.ok(await p.isDisabled('#savedZip'));
    await p.click('#eject');assert.equal(await text('#gain'),'72%');
    await write(0);await p.click('#reboot');
    assert.equal(await text('#workName'),'JAZZ 90');
    assert.equal(await text('#editState'),'Revision 2');
    assert.equal(await text('#gain'),'72%');
    assert.equal(await p.inputValue('#trigger'),'First note');
    assert.equal(await p.inputValue('#monitor'),'APC keys');
    assert.equal(await p.inputValue('#routing'),'Computer');
    await zip('replacement');
    execFileSync('python3',['-c',`import hashlib, json, sys, zipfile, zlib
from pathlib import Path
for version, expected in json.loads(Path('../r65/results.json').read_text())['manifests'].items():
 with zipfile.ZipFile(Path(sys.argv[1])/(version+'.zip')) as z:
  assert not z.testzip() and len(z.namelist()) == 18
  root = ('NIGHT 8' if version=='original' else 'JAZZ 90')+'/'
  raw = z.read(root+'manifest.json')
  assert hashlib.sha256(raw).hexdigest()==expected
  for f in json.loads(raw)['files']:
   data = z.read(root+f['path'])
   assert len(data)==f['bytes'] and zlib.crc32(data)==int(f['crc32'],16)`,tmp]);
    await p.locator('#level').press('Home');
    await write(4);await status(/Check the card/);
    await p.click('#reboot');await p.click('#accept');
    assert.equal(await text('#editState'),'Revision 3');
    assert.equal(await text('#gain'),'0%');
    await p.click('#eject');await p.click('#reboot');
    assert.equal(await text('#workName'),'Built-in');
    await p.click('#eject');assert.equal(await text('#workName'),'Built-in');
    await entry('Load JAZZ 90').click();
    await p.fill('#saveName','A'.repeat(24));
    await write(0,false);
    for(const w of sizes)await fit(p,w);
    await write(5);await status(/read-only/);
    assert.deepEqual(JSON.parse(await downloads(p,'#report')),JSON.parse(fs.readFileSync('../r65/results.json')));
    assert.deepEqual(await downloads(p,'#trace65'),fs.readFileSync('../r65/replay.jsonl'));
    await p.click('#startOver');await p.click('#accept');
    assert.equal(await text('#workName'),'NIGHT 8');
    assert.equal(await p.locator('.entry').count(),1);
    await p.click('#preview');await p.evaluate(()=>{location.hash='#studio'});
    await p.waitForSelector('#files button');await p.click('#linkSaves');
    assert.equal(await p.locator('dialog[open]').count(),0);
    assert.equal(await p.locator('.entry').count(),1);
    running();
    // R91. All three tracks, live conflict detection, actual digital output and media faults.
    await p.click('#linkRestore');
    await p.waitForSelector('#accept91:enabled');
    const message = async re=>assert.match(await text('#message91'),re);
    const click91 = async name=>p.click('#'+name+'91');
    const choose91 = async (name,v)=>p.selectOption('#'+name+'91',String(v));
    const report91 = async ()=>JSON.parse(await downloads(p,'#report91'));
    const proof=JSON.parse(fs.readFileSync('../r91/results.json'));
    const initial91=await report91();
    assert.deepEqual(initial91.rehearsal,proof);
    assert.deepEqual(initial91.session.rig,proof.trials.daybreak.rig);
    assert.deepEqual(initial91.session.next,proof.trials.selective.rig);
    assert.equal(await p.locator('#lanes91 rect').count(),122);
    assert.equal(await p.locator('#diff91 .changed').count(),1);
    for(const w of sizes)await fit(p,w);
    await fit(p,1280);
    await p.click('#help');await p.waitForSelector('#aboutRestore');
    await p.keyboard.press('Escape');
    await click91('reset');assert.equal(await text('#accept91'),'Take snapshot');
    await click91('accept');await message(/Saved JAZZ 90/);
    await click91('cancel');await message(/cancelled/);
    await choose91('lane0',1);await message(/share a destination/);
    assert.equal(await p.isChecked('#share91'),false);
    await p.check('#share91');await message(/Reed and Halo will share Soft Keys on Ch 7/);
    await choose91('lane2',1);await message(/All three tracks will share Soft Keys on Ch 7/);
    await choose91('lane2',15);await message(/Assign a destination/);
    await choose91('lane2',2);
    await p.uncheck('#share91');await message(/share a destination/);
    assert.equal((await report91()).session.plan,0);
    await p.check('#share91');await click91('accept');
    const shared91=(await report91()).session;
    assert.deepEqual(shared91.rig.song.binding,[1,1,2]);
    assert.deepEqual(shared91.meter,proof.trials.selective.meter);
    assert.equal(shared91.writes,initial91.session.writes);
    await click91('save');await choose91('boot',1);await click91('choose');
    await click91('today');await click91('restart');
    assert.equal(await p.isChecked('#share91'),true);
    assert.deepEqual((await report91()).session.rig,shared91.rig);
    await click91('full');assert.equal(await p.isVisible('#share91'),false);
    await click91('reset');await click91('accept');
    assert.equal(await p.isChecked('#share91'),false);
    await choose91('lane0',1);
    await choose91('lane1',15);await message(/Assign a destination/);
    await choose91('lane1',0);await message(/verified/);
    await click91('accept');
    const swap91=(await report91()).session;
    assert.deepEqual(swap91.rig,proof.trials.swapped.rig);
    assert.equal(swap91.writes,initial91.session.writes);
    await click91('reset');await click91('accept');
    await click91('full');await message(/19 files verified/);
    await choose91('fault',1);await message(/incomplete/);
    await click91('song');await message(/Chime is unnecessary/);
    await click91('accept');await message(/restored on Soft Keys/);
    let s91=(await report91()).session;
    assert.deepEqual(s91.rig,proof.trials.selective.rig);
    assert.deepEqual(s91.meter,proof.trials.selective.meter);
    await click91('save');await message(/Saved REMIX version 1/);
    await choose91('boot',1);await click91('choose');await click91('restart');
    s91=(await report91()).session;
    assert.equal(s91.boot,'REMIX');
    assert.deepEqual(s91.rig,proof.trials.selective.rig);
    await choose91('fault',2);await message(/integrity/);
    await choose91('fault',0);
    await click91('full');await click91('accept');
    s91=(await report91()).session;
    assert.deepEqual(s91.rig,proof.trials.full.rig);
    assert.deepEqual(s91.meter,proof.trials.full.meter);
    assert.equal(await p.locator('#before91 path').getAttribute('d'),await p.locator('#after91 path').getAttribute('d'));
    await choose91('fault',13);await click91('save');await click91('save');
    await message(/Previous REMIX version 1 survived/);
    await click91('reset');await click91('accept');await click91('accept');
    await choose91('fault',11);await click91('save');await message(/No partial REMIX/);
    await click91('song');await click91('accept');await choose91('fault',14);
    await click91('save');await message(/complete REMIX survived/);
    assert.equal((await report91()).session.boot,'DAYBREAK');
    await click91('load');await message(/REMIX loaded/);
    await click91('today');await message(/DAYBREAK reopened/);
    await p.click('#linkSaves');await p.click('#linkRestore');
    await message(/Pending confirmation cancelled/);
    const returned91=(await report91()).session;
    assert.equal(returned91.mix,1);
    assert.equal(returned91.plan,0);
    await click91('accept');await click91('accept');
    await click91('save');
    assert.equal(await text('#save91'),'Confirm replace');
    await p.click('#linkSD');await p.click('#linkRestore');
    assert.equal(await text('#save91'),'Replace REMIX');
    assert.equal((await report91()).session.dirty,1);
    await p.locator('.brand').focus();await p.keyboard.press('Enter');
    await p.waitForURL('https://lab.invalid/minimidi');
    await p.context().setOffline(true);
    await p.goto(pathToFileURL(path.resolve('build/Object-Store.html')).href);
    await p.click('#linkMedia');await fit(p,390);
    assert.deepEqual(tide,await downloads(p,'#kit138'));
    console.log('Passed R140 voice comparison, R138 matched reads, SD/USB saves, evidence, parity and offline kit.');
    await p.click('#linkBank');await fit(p,390);
    assert.deepEqual(await downloads(p,'#bankZip'),kit103);
    console.log('Passed R103 four measured loads, help, live ZIP and offline ZIP.');
    await p.click('#linkUSB');await p.waitForSelector('#files button');
    await p.click('#linkSaves');await p.waitForSelector('#preview:enabled');
    await write(0,false);assert.deepEqual(await downloads(p,'#savedZip'),renamed);
    await p.click('#linkRestore');await p.waitForSelector('#accept91:enabled');
    await click91('accept');await message(/restored on Soft Keys/);
    assert.deepEqual((await report91()).session.rig,proof.trials.selective.rig);
    console.log('Passed R91 snapshot, selective and full restore, channel conflicts, boot, faults and offline replay.');
    assert.deepEqual(errors,[]);
    console.log('Passed R65 saved ZIPs, fault cases, boot, late media, cancellation, navigation and offline save.');
    console.log('Passed 240 replay cases, both trace exports and kit hashes, faults, recovery, navigation, controls, offline and '+sizes.length+' widths.');
  }finally{await browser.close();fs.rmSync(tmp,{recursive:true,force:true})}
})().catch(e=>{console.error(e);process.exitCode=1});
