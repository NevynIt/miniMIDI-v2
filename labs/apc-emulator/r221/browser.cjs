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
  await page.waitForFunction(()=>document.querySelector('#status').textContent==='55 packets');
  const lit=id=>page.locator('#'+id).evaluate(el=>Array.from(el.children,(c,i)=>c.style.background?i:-1).filter(i=>i>=0));
  const trace=()=>page.textContent('#log');
  assert.match(await trace(),/19 96 08 05/);
  assert.deepEqual(await lit('keys'),[12]);
  assert.deepEqual(await lit('strip'),[51]);
  assert.deepEqual(await lit('grid'),[36]);
  assert.deepEqual(await lit('pads'),[24]);
  await page.click('#release');
  assert.deepEqual(await lit('keys'),[]);
  await page.check('#reverse');
  assert.deepEqual(await lit('strip'),[36]);
  assert.equal(await trace(),'No changes');
  await page.check('#layer');
  assert.equal(await trace(),'19 96 08 29');
  await page.click('#up');
  assert.equal(await trace(),'19 96 08 00');
  for(const id of ['strip','grid','pads'])assert.deepEqual(await lit(id),[]);
  await page.selectOption('#pitch','71');
  await page.click('#press');
  assert.deepEqual(await lit('pads'),[35]);
  assert.deepEqual(await lit('strip'),[25]);
  assert.equal(await page.getAttribute('.brand','href'),'/minimidi');
  assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  assert.deepEqual(errors,[]);
  console.log(width,'passed',page.url());
  await page.close();
 }
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
