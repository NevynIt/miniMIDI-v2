const {chromium}=require('playwright-core'),assert=require('node:assert/strict');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME,args:['--no-sandbox']});
 try{
 const page=await browser.newPage({viewport:{width:390,height:900}});
 const errors=[];
 page.on('pageerror',e=>errors.push(e.message));
 page.setDefaultTimeout(3000);
 await page.addInitScript(()=>{
   const s=new Array(352).fill(0);
   s[1]=1;s[3]=16383;s[20]=21;s[21]=88;s[22]=60;s[265]=5;
   window.calls=[];
   window.Crossing={snapshot:()=>JSON.stringify([s,'',0,0,'','',false]),select(){},selected:()=>'',drumLevel:()=>100,
    act(...a){calls.push(a);if(a[0]===19)s[10]=a[2]},file(...a){calls.push(['file',...a])},sound(on){calls.push(['service',on])}};
   window.confirm=()=>true;
 });
 await page.goto('file://'+process.cwd()+'/assets/index.html');
 const click=s=>page.locator(s).click();
 const take=()=>page.evaluate(()=>calls.splice(0));
 async function slide(selector,y){
   const b=await page.locator(selector).boundingBox();
   await page.mouse.move(b.x+12,b.y+y);await page.mouse.down();
   await page.mouse.move(b.x+b.width-12,b.y+y,{steps:60});await page.mouse.up();
 }
 await slide('#manual',35);
 const notes=(await take()).filter(a=>a[0]===12);
 assert.deepEqual(notes.filter(a=>a[3]).map(a=>a[2]),Array.from({length:13},(_,i)=>60+i));
 assert.deepEqual(notes.filter(a=>!a[3]).map(a=>a[2]),notes.filter(a=>a[3]).map(a=>a[2]));
 await click('nav button:nth-child(6)');
 assert.equal(await page.locator('#patches button').count(),15);
 assert.equal(await page.locator('#picks button').count(),12);
 assert.equal(await page.locator('#songs button').count(),4);
 assert.equal(await page.locator('#gm option').count(),136);
 await page.selectOption('#gm','151');await click('#loadGM');
 assert.ok((await take()).some(a=>a[0]===10&&a[1]===1&&a[2]===151));
 await click('nav button:nth-child(6)');
 await page.selectOption('#targetSlot','3');
 await click('#patches button:text-is("Organ")');
 assert.ok((await take()).some(a=>a[0]===10&&a[1]===3&&a[2]===14));
 await click('nav button:nth-child(2)');
 await click('#arrange summary');
 await page.selectOption('#scenePick','4');
 await page.fill('#duration','16');await click('#resizeScene');
 await page.fill('#order','AEA');await click('#setChain');
 await page.selectOption('#partPick',{label:'1'});await click('#editPart');
 const edits=await take();
 for(const [op,a,b] of [[35,4,16],[34,32,3],[33,2,4]])
   assert.ok(edits.some(x=>x[0]===op&&x[1]===a&&x[2]===b));
 await click('#gridView');
 console.log('Arrange scenes E, slot 1, 16 steps, AEA passed');
 await page.selectOption('#page','7');await page.waitForTimeout(200);
 await page.locator('apc-key-25 .pad').nth(9).click();
 await page.waitForTimeout(100);
 assert.ok((await take()).some(a=>a[0]===10&&a[1]===3&&a[2]===0));
 await click('#gridView');
 await click('#padGrid button:nth-child(3)');
 await page.waitForTimeout(100);
 assert.ok((await take()).some(a=>a[0]==='file'&&a[1]===6&&a[2]===1));
 await click('nav button:nth-child(3)');
 await click('#glide');
 await page.waitForTimeout(200);
 const rail=await page.locator('#rail').boundingBox();
 await page.mouse.move(rail.x+25,rail.y+35);await page.mouse.down();
 await page.mouse.move(rail.x+310,rail.y+35,{steps:40});await page.mouse.up();
 const p85=(await take()).filter(a=>a[0]===13);
 assert.ok(p85.length>=12);
 assert.deepEqual(p85.filter(a=>a[2]).map(a=>a[1]),p85.filter(a=>!a[2]).map(a=>a[1]));
 await click('#glide');
 console.log('P85 swipe matched presses and releases',p85.length/2);
 await click('#shutdown');
 assert.ok((await take()).some(a=>a[0]==='service'&&!a[1]));
 assert.deepEqual(errors,[]);
 console.log('Chromium mock bridge passed 13 chromatic presses and releases, Files 4 songs and 15 instruments, Organ on slot 3, APC Tines on slot 3, grid Moon Kite, stop service');
 }finally{await browser.close()}
})();
