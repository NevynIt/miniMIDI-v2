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
  await page.waitForFunction(()=>document.querySelector('#status').textContent.includes('Session 1'));
  const check=async(x,y)=>assert.equal(await page.textContent('#values'),'X '+x+' · Y '+y)
  const trace=async pattern=>assert.match((await page.textContent('#log')).split('\n')[0],pattern)
  await check(64,64)
  await page.click('#right');await check(80,64);await trace(/b0 4a 50/)
  await page.locator('#y').press('Home');await check(80,127)
  const box=await page.locator('#pad').boundingBox()
  await page.mouse.move(box.x+1,box.y+box.height/2);await page.mouse.down()
  await check(0,64);await page.mouse.up();await check(64,64)
  await page.check('#hold');await page.mouse.click(box.x+1,box.y+box.height/2);await check(0,64)
  assert.equal(await page.textContent('#sound'),'Enable sound')
  await page.click('#sound');await page.waitForFunction(()=>document.querySelector('#sound').textContent==='Mute sound')
  await page.keyboard.down('c');await trace(/90 3c 64/)
  await page.keyboard.up('c');await trace(/80 3c 00/)
  await page.locator("#y").press("Home");await page.click("#key");await page.click("#reset");await check(64,64)
  await trace(/b0 4a 40 \/ b0 01 40 \/ 80 3c 00/)
  await page.click('#sound');assert.equal(await page.textContent('#sound'),'Enable sound')
  await page.click('#key');await page.evaluate(()=>window.dispatchEvent(new Event('blur')))
  await trace(/80 3c 00/)
  assert.equal(await page.getAttribute('.brand','href'),'/minimidi')
  assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
  assert.deepEqual(errors,[])
  console.log(width,'passed',page.url())
  await page.close()
 }
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
