const assert=require('node:assert/strict');
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const {execFileSync}=require('node:child_process');
const files=['Tracks','Rhythm'].map(n=>'/tmp/minimidi-circuit/'+n+'.zip');
const url=process.argv[2]||pathToFileURL('/mnt/data/Circuit/R203/controller.html').href;
(async()=>{
 const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output']});
 try{
  const page=await browser.newPage({viewport:{width:390,height:844}});
  page.setDefaultTimeout(5000);
  const errors=[],requests=[];
  page.on('pageerror',e=>errors.push(e.message));
  page.on('request',req=>requests.push(req.url()));
  await page.addInitScript(()=>{
    window.peak=0;
    const start=AudioBufferSourceNode.prototype.start;
    AudioBufferSourceNode.prototype.start=function(...args){
      for(const x of this.buffer.getChannelData(0))window.peak=Math.max(peak,Math.abs(x));
      return start.apply(this,args);
    };
  });
  await page.goto(url);
  if(url.includes('controller.html'))assert.equal(await page.getAttribute('a:text("Studio playlist")','href'),'./index.html');
  await page.locator('a[href="#local"]').click();
  await page.evaluate(()=>{
    window.progressSeen=0;
    new MutationObserver(()=>{if(!document.querySelector('#progress').hidden)progressSeen++})
     .observe(document.querySelector('#progress'),{attributes:true});
  });
  async function pick(selector,paths){
    const waiting=page.waitForEvent('filechooser');
    await page.locator(selector).click();
    await (await waiting).setFiles(paths);
    await page.waitForFunction(()=>document.querySelector('#progress').hidden);
  }
  async function preview(){
    await page.click('#load');
    await page.waitForFunction(()=>/Press Play|unchanged|Inspection only/.test(document.querySelector('#result').textContent));
    return page.textContent('#result');
  }
  await page.click('#sound');
  for(const [paths,counts] of [[[files[0]],[16,7,8]],[[files[1]],[16]],[files,[16,7,8,16]]]){
    await pick('#zip',paths);
    const groups=await page.locator('optgroup').evaluateAll(gs=>gs.map(g=>g.children.length));
    console.log(await page.textContent('#archiveInfo'),await page.textContent('#result'));
    assert.deepEqual(groups,counts);
    assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
    const total=paths.length===1?1:47;
    for(let i=0;i<total;i++){
      await page.selectOption('#files',{index:i});
      const result=await preview();
      console.log(i,result);
      assert.match(result,/Press Play/);
      assert.match(await page.textContent('#head'),/Stopped.*0 gates/);
      assert.ok(await page.locator('#grid .hit').count());
      if(url.startsWith('http')||total===1||[16,23].includes(i)){
        await page.waitForTimeout(140);
        await page.evaluate(()=>window.peak=0);
        await page.click('#play');
        await page.waitForFunction(()=>window.peak>0&&document.querySelector('#head').textContent.includes('1 gates'));
        await page.click('#stop');
        assert.match(await page.textContent('#head'),/Stopped.*0 gates/);
        console.log('Muted playback peak',await page.evaluate(()=>peak));
      }
    }
  }
  await page.click('#sound');
  assert.equal(await page.textContent('#sound'),'Enable sound');
  assert.ok(await page.evaluate(()=>progressSeen>0));
  const grid=()=>page.locator('#grid button').evaluateAll(nodes=>nodes.map(x=>x.title));
  const before=await grid();
  for(const [mode,pattern] of [['short',/complete ZIP/],['empty',/No NCS/],['big',/200 kB/],['crc',/CRC mismatch/]]){
    const buffer=execFileSync('python3',['-c',`import io,sys,zipfile
b=io.BytesIO()
m=sys.argv[1]
with zipfile.ZipFile(b,'w') as z:
 z.writestr('x.wav' if m=='empty' else 'x.ncs',bytes(200001 if m=='big' else 4))
d=bytearray(b.getvalue())
if m=='crc':d[d.index(b'PK\\x01\\x02')+16]^=1
sys.stdout.buffer.write(d[:4] if m=='short' else d)`,mode]);
    await pick('#zip',{name:mode+'.zip',mimeType:'application/zip',buffer});
    assert.match(await page.textContent('#result'),pattern);
    assert.deepEqual(await grid(),before);
    assert.ok(await page.isDisabled('#load'));
  }
  for(const [name,bytes] of [['a.cpb',Buffer.alloc(340)],['b.syx',Buffer.from([240,0,32,41,1,100,0,1,0,...Buffer.alloc(340),247])]]){
    await pick('#one',{name,mimeType:'application/octet-stream',buffer:bytes});
    assert.match(await preview(),/Inspection only/);
    assert.deepEqual(await grid(),before);
  }
  assert.deepEqual(errors,[]);
  assert.deepEqual(requests,[url]);
  console.log('PASS',url,'ZIP progress, Pack counts, preview, muted Play/Stop, CRC/size/truncation/no projects, CPB/SYX, zero uploads');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
