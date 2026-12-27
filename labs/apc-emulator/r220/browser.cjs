const {chromium}=require('playwright'),assert=require('node:assert/strict');
(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output']});
 try{
 for(const width of [360,1280]){
  const page=await b.newPage({viewport:{width,height:820}});
  const errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  page.setDefaultTimeout(4000);
  await page.goto(process.argv[2]);
  await page.waitForFunction(()=>document.querySelector('#status').textContent.includes('Online'));
  const click=async(...ids)=>{for(const id of ids)await page.click('#'+id)};
  const list=()=>page.locator('#log td:nth-child(2)').allTextContents();
  await click('replay');
  assert.deepEqual(await list(),['Tap','Turn','Hold','End','Turn','Cancel','Lost']);
  assert(await page.isDisabled('#key'));
  await page.fill('#delay','399');await page.locator('#delay').press('Tab');
  await click('replay');
  assert.deepEqual((await list()).slice(0,2),['Hold','End']);
  await click('reset','shift','key','page','shift','long','key','left');
  assert.deepEqual(await list(),['Hold','End','Turn']);
  assert.deepEqual(await page.locator('#log tr').nth(1).locator('td').allTextContents(),['19200','End','–','Yes','1']);
  await click('key','unplug');
  assert.deepEqual((await list()).slice(-2),['Cancel','Lost']);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  assert.equal(await page.getAttribute('.brand','href'),'/minimidi');
  assert.deepEqual(errors,[]);
  console.log(width,'px: threshold crossing, page and Shift capture, dial, cancel and loss passed');
  await page.close();
 }
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
