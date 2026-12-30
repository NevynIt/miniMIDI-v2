const {chromium}=require('playwright'),assert=require('node:assert/strict');
const site=new URL('standard/',process.env.APC_URL||'http://127.0.0.1:8103/').href;
(async()=>{
  const browser=await chromium.launch({args:['--no-sandbox']});
  try{
    for(const width of [390,1280]){
      const context=await browser.newContext({viewport:{width,height:840},hasTouch:width===390});
      context.setDefaultTimeout(5000);
      const errors=[];
      context.on('page',p=>p.on('pageerror',err=>errors.push(err.message)));
      const page=await context.newPage();
      const cmd=k=>page.click('[data-rack="'+k+'"]');
      await page.goto(site+'inventory.html#catalogue');
      await page.click('[data-add-rack="midiIn"] + a');
      await page.waitForSelector('[data-node="n1"]');
      const [library]=await Promise.all([context.waitForEvent('page'),cmd('library')]);
      await library.click('[data-add-rack="sound.kit"]');
      await page.waitForSelector('[data-node="n2"]');
      await cmd('add');
      await page.fill('#findModule','audioOut');
      await cmd('addType:audioOut');
      await cmd('socket:n1:out:out');
      assert.ok(await page.isDisabled('[data-rack="socket:n2:in:level"]'));
      await cmd('socket:n2:in:notes');
      await cmd('socket:n3:in:in');
      await cmd('socket:n2:out:sound');
      assert.equal(await page.evaluate(()=>studio.plan.edges.length),2);
      await page.click('[data-node="n2"]');
      const [source]=await Promise.all([context.waitForEvent('page'),page.click('#rackEditor .sourceLink')]);
      await source.waitForFunction(()=>document.querySelector('#selection')?.value==='sound.kit' && document.querySelector('#code')?.value.length>0);
      await source.close();
      const report=await context.newPage();
      await report.goto(site+'inventory.html#catalogue');
      await report.click('[data-add-rack="sound.piano"]');
      await page.waitForSelector('[data-node="n4"]');
      await cmd('undo');
      assert.deepEqual(await page.evaluate(()=>[studio.plan.nodes.size,studio.plan.edges.length]),[3,2]);
      assert.deepEqual(errors,[]);
      console.log(width,'px library, wiring, C++ and undo OK');
      await context.close();
    }
  }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
