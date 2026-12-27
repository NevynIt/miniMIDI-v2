const {chromium}=require('playwright'),assert=require('node:assert/strict');
(async()=>{
 const b=await chromium.launch({args:['--mute-audio']});
 try{
 const page=await b.newPage();page.setDefaultTimeout(4000);
 page.on('pageerror',console.error);
 await page.goto(process.argv[2]);
 await page.click('[href="i02.html"]');
 await page.waitForSelector('pre b');
 for(const [keys,pedals] of [['88','3'],['25','0']]){
 await page.selectOption('#k',keys);await page.selectOption('#p',pedals);
 for(const [id,event] of [['arp','Pulse'],['kit','Kit'],['busy','Busy']]){
 await page.click('#'+id);assert((await page.innerText('pre b')).includes(event));
 }
 await page.click('#next');
 const row=await page.innerText('output');
 console.log(keys,pedals,row);assert(row.includes('Cable 0 []')&&row.includes('Cable 1 [60]'));
 }
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 await page.focus('header a');await page.keyboard.press('Enter');await page.waitForURL('**/minimidi'); console.log('Labs navigation',page.url())
 }finally{await b.close()}
})()
