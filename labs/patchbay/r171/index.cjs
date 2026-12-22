const {chromium}=require('playwright')
const fs=require('node:fs'),path=require('node:path')
const {pathToFileURL,fileURLToPath}=require('node:url')
const assert=require('node:assert/strict')
const root=path.resolve(process.argv[2])
const url=pathToFileURL(path.join(root,'index.html'))
async function test(){
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-background-networking']})
 try{
  for(const width of [390,1280]){
   const page=await b.newPage({viewport:{width,height:900},permissions:[],offline:true})
   await page.goto(url.href)
   const links=await page.locator('a').evaluateAll(a=>a.map(el=>el.getAttribute('href')))
   for(const link of links){
    if(link==='/minimidi')continue
    if(link.startsWith('#'))assert.equal(await page.locator(link).count(),1)
    else assert(fs.statSync(fileURLToPath(new URL(link,url))).isFile())
   }
   assert.equal(await page.locator('tbody tr').count(),9)
   assert.equal(await page.locator('tbody td span').count(),54)
   assert.equal(await page.locator('.limited').count(),3)
   assert.equal(await page.locator('.art[download]').count(),9)
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
   await page.locator('tbody th a').last().focus()
   await page.keyboard.press('Enter')
   assert(page.url().endsWith('#android'))
   await page.locator('#android summary').click()
   assert.match(await page.locator('#android details').innerText(),/6c0cc30d/)
   console.log(width,'px,',links.length,'anchors, 9 packages, 54 grades, keyboard navigation and hashes OK')
   await page.close()
  }
 }finally{await b.close()}
}
test().catch(e=>{console.error(e);process.exitCode=1})
