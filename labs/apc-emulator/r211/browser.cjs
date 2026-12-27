const {chromium}=require('playwright'),assert=require('node:assert/strict');
(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output']});
 try{
 for(const width of [360,1280]){
  const page=await b.newPage({viewport:{width,height:840}});
  const errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  page.setDefaultTimeout(4500);
  await page.goto(process.argv[2]);
  const check=async(id,s)=>assert.equal((await page.textContent('#'+id)).trim(),s);
  await page.waitForFunction(()=>document.querySelector('#last').textContent==='1');
  await check('geometry','8 × 8');
  await page.click('#reset');await page.click('#step');await page.click('#send');await page.click('#send');
  await check('queue','1 / 3');await check('drop','1 · last #2');
  await page.click('#bad');await check('status','Refused · stride too short');await check('queue','1 / 3');
  await page.click('#finish');await check('queue','– / 3');await page.click('#finish');
  await check('last','3');await check('midi','19 90 20 05');
  await page.locator('#limit').press('Home');await page.click('#finish');
  assert.match(await page.textContent('#bytes'),/^(00 ?)+$/);
  await page.locator('#limit').press('End');
  for(const [id,geo,frames] of [[0,'128 × 64','1024'],[1,'25 × 1','32'],[2,'8 × 8','32'],[3,'240 × 240','7200']]){
   await page.selectOption('#mode',String(id));await page.click('#finish');
   await check('geometry',geo);await check('clock',frames);await check('last','1');
   const visible=await page.evaluate(()=>{
    const c=document.querySelector('canvas'),pixels=c.getContext('2d').getImageData(0,0,c.width,c.height).data;
    return pixels.some((v,i)=>i%4!==3&&v>0);
   });
   assert(visible);assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  }
  assert.equal(await page.getAttribute('.brand','href'),'/minimidi');
  assert.deepEqual(errors,[]);
  console.log(width,'px: all 4 decoded canvases, service clocks, queue replacement, invalid stride, brightness and MIDI passed');
  await page.close();
 }
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
