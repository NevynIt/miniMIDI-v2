// Strictly digital. This harness rejects any device attempt, including AudioContext.
// See tests/sound.cjs for separate monitor checks with Chromium's null sink.
const { chromium }=require('playwright')
const fs=require('node:fs')
const { createHash }=require('node:crypto')
const { execFileSync }=require('node:child_process')
const path=require('node:path')
const { pathToFileURL }=require('node:url')
const assert=require('node:assert/strict')
const build=path.resolve(__dirname,'../build-r117')
const live=process.env.R117_URL
const href=live?new URL('r117/',live).href:pathToFileURL(path.join(build,'Quartet.html')).href
async function audit(browser){
  const ctx=await browser.newContext({offline:!live,permissions:[],acceptDownloads:true})
  const page=await ctx.newPage()
  const errors=[]
  page.setDefaultTimeout(5000)
  page.on('pageerror',e=>errors.push(e.message))
  page.on('console',e=>{if(e.type()==='error')errors.push(e.text())})
  await page.addInitScript(()=>{
    function forbidden(){window.unexpected=true;throw Error('No device access')}
    window.AudioContext=window.webkitAudioContext=window.Audio=forbidden
    navigator.requestMIDIAccess=forbidden
    if(navigator.mediaDevices)navigator.mediaDevices.getUserMedia=forbidden
    HTMLMediaElement.prototype.play=forbidden
  })
  const loc=s=>page.locator(s)
  const click=s=>page.click(s)
  const shot=name=>page.screenshot({path:path.join(build,name+'.png'),fullPage:true})
  const text=s=>loc(s).innerText()
  const wait=async s=>page.waitForFunction(t=>document.getElementById('message').textContent.includes(t),s)
  const press=async (id,option)=>page.selectOption('#'+id,String(option))
  const ready=async()=>{
    await page.waitForSelector('#play:enabled')
    await page.evaluate(()=>document.fonts.ready)
    assert.equal(await loc('#error').isVisible(),false)
    assert.equal(await text('#mode'),'Ready')
    assert.equal(await text('#sound'),'Enable sound')
  }
  async function checkLayout(){
    const bad=await page.evaluate(()=>{
      const broken=[...document.querySelectorAll('button,select,.track,header,.transport')].filter(el=>{
        const b=el.getBoundingClientRect()
        return b.left<0 || b.right>innerWidth+1 || el.scrollWidth>el.clientWidth+1
      }).map(el=>el.id||el.className)
      if(document.documentElement.scrollWidth>innerWidth)broken.push('document')
      return broken
    })
    if(bad.length)await shot('overflow')
    assert.deepEqual(bad,[],JSON.stringify(page.viewportSize())+' clip '+bad)
  }
  if(live) {
    await page.goto(live)
    assert.equal(await loc('#quartet').getAttribute('href'),'./r117/')
    for(const width of [1440,1071,995,760,480,390,320]) {
      await page.setViewportSize({width,height:820})
      assert(await loc('#quartet').isVisible())
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
    }
    await click('#quartet')
  } else await page.goto(href)
  await ready()
  assert.equal(page.url(),href)
  assert.equal(await loc('.brand').getAttribute('href'),'/minimidi')
  for(const width of [1366,1072,950,841,815,725,581,525,390,320]) {
    await page.setViewportSize({width,height:940})
    await checkLayout()
    if([1366,390].includes(width))await shot('ready-'+width)
  }
  if(!live) {
    // Compare every byte, including status and all six stereo stems.
    for(let i=0;i<3;i++){
      const expected=createHash('sha256').update(execFileSync(path.join(build,'native'),[String(i)],{maxBuffer:24*1024*1024})).digest('hex')
      const actual=await page.evaluate(async take=>{
        if(!api.start_take(take))throw Error('bank')
        const bytes=new Uint8Array(16000*rowSize)
        for(let k=0;k<16000;k+=50) {
          const ptr=api.advance(50)
          bytes.set(ram.subarray(ptr,ptr+50*rowSize),k*rowSize)
        }
        const hash=await crypto.subtle.digest('SHA-256',bytes)
        return Array.from(new Uint8Array(hash),x=>x.toString(16).padStart(2,'0')).join('')
      },i)
      assert.equal(actual,expected)
      console.log('Chromium take',i,actual)
    }
    await page.reload()
    await ready()
  }
  await click('[data-parts="14"]')
  await wait('Applied together')
  assert.equal(await text('#revision'),'Rev 2')
  assert.equal(await loc('.track.on').count(),4)
  assert.equal(await loc('#votes .got').count(),4)
  await checkLayout()
  await shot('group-320')
  await page.setViewportSize({width:1280,height:910})
  await page.waitForSelector('#clip.lit')
  await shot('quartet')
  await click('#try')
  await wait('Charlie did not reply')
  assert.equal(await text('#revision'),'Rev 2')
  assert.equal(await loc('.track.on').count(),4)
  for(const [fault,error] of [[2,'Bravo did not reply'],[8,'Delta did not reply'],[1,'Alpha did not reply'],
      [17,'Too little RAM'],[18,'Echo would feed itself'],[19,'older revision'],[16,'Charlie restarted']]) {
    await press('fault',fault)
    await click('#try')
    await wait(error)
    assert.equal(await text('#revision'),'Rev 2')
  }
  assert.equal(await loc('.track.on').count(),3)
  await click('[data-bit="4"]')
  await wait('Applied together')
  assert.equal(await loc('.track.on').count(),4)
  await press('room',1)
  await wait('Applied together')
  assert.equal(await loc('#room').inputValue(),'1')
  await press('lr',6)
  await wait('Applied together')
  assert.equal(await loc('#monitor').inputValue(),'5')
  assert.equal(await loc('.wires path.lit').count(),2)
  assert.equal(await loc('#lr').inputValue(),'6')
  await click('[data-bit="2"]')
  await page.keyboard.press('Escape')
  await wait('Panic cleared')
  assert.equal(await loc('.track.on').count(),0)
  assert(await loc('#try').isDisabled())
  await click('#play')
  assert.equal(await text('#mode'),'Tour')
  await click('#play')
  assert.equal(await text('#mode'),'Stopped')
  await click('#proof > summary')
  for(const [id,file] of [['trace','trace.csv'],['summary','bars.csv'],['vectors','routing.json'],['packets','packets.csv']]) {
    const [download]=await Promise.all([page.waitForEvent('download'),click('#'+id)])
    assert.ok(fs.readFileSync(await download.path()).equals(fs.readFileSync(path.join(__dirname,'results',file))))
  }
  await click('#faultTour')
  await wait('Charlie did not reply')
  await shot('refusal')
  assert.equal(await text('#revision'),'Rev 2')
  await click('#panic')
  assert(!await page.evaluate(()=>window.unexpected))
  assert.deepEqual(errors,[])
  await ctx.close()
  console.log('PASS',href,'layouts, controls, assembly of votes, stale/failed changes, rejoin, print, Panic, restart and downloads')
}
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-background-networking']})
 try{await audit(b)}finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
