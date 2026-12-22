const {chromium}=require("playwright"),assert=require('node:assert/strict');
(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-background-networking']});
 try{
 for (const width of [390,1280]){
  const page=await b.newPage({viewport:{width,height:800},permissions:[]});
  let errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.addInitScript(()=>{
    function deny(){throw Error("No sound or device access")}
    window.AudioContext=window.webkitAudioContext=window.Audio=deny;
    navigator.requestMIDIAccess=deny;
    if(navigator.mediaDevices)navigator.mediaDevices.getUserMedia=deny;
  });
  const url=process.argv[2]; await page.route('**/*',r=>r.request().url().startsWith(url)?r.continue():r.abort());
  await page.goto(url);const control=page.locator('#parity summary');
  await control.focus({timeout:4000});await page.keyboard.press('Enter');
  assert(await page.locator('#parity strong').isVisible());assert.match(await page.locator('#parity').innerText(),/48,000 stereo/);
  assert.equal(await page.locator('.brand a').getAttribute('href'),'/minimidi');
  assert.equal(await page.locator('#enable').textContent(),'Enable sound');
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  assert.deepEqual(errors,[]); console.log('PASS',width,'R158 details, no permissions, sound off, Labs link');await page.close();
 }
 }finally{await b.close()}
})()
