const {chromium}=require('playwright');
const assert=require('node:assert/strict');
(async()=>{
  const browser=await chromium.launch();
  try {
    const page=await browser.newPage();
    const errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    await page.setContent(require('fs').readFileSync('wrap.html','utf8'));
    await page.addScriptTag({content:`
      const native=false,parts=PianoWrapParts(),colors=parts.map(()=> 'cyan'),events=[];
      function PianoWrapParts(){return ['Kit','Bass','Reed']}
      function midi(...args){events.push(args)}
    `});
    for(const path of ['wrap.js','wrap-ui.js']) await page.addScriptTag({path});
    const result=await page.evaluate(()=>{
      document.querySelector('#wrap').hidden=false;
      wrapDevice('test','Keys');
      document.querySelector('[name=enabled]').click();
      const lamp=n=>getComputedStyle(document.querySelector('.piano button[value="'+n+'"]')).boxShadow;
      const key=n=>wrapInput(144,n,90), up=n=>wrapInput(128,n,0);
      wrapInput(176,67,127);
      key(23);up(23);key(83);key(90);up(90);
      const off=lamp(90);
      document.querySelector('[name=lights]').click();
      const on=lamp(90);
      up(83);key(65);wrapInput(176,67,0);up(65);
      return {off,on,note:lamp(65),events};
    });
    assert.match(result.off,/rgba\(0, 0, 0, 0\)/);
    for(const lamp of [result.on,result.note]) assert.match(lamp,/255, 218, 56/);
    assert.deepEqual(result.events,[[3,18,66,90],[3,18,66,0]]);
    assert.deepEqual(errors,[]);
    console.log('Headless lamps and simulated MIDI passed');
  } finally {await browser.close()}
})()
