// Silence is enforced independently of the monitor preference. See
// ../tests/sound.cjs for separate tests of the opt-in null sink.
const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const fs=require('node:fs')
const path=require('node:path')
const {pathToFileURL}=require('node:url')
const build=path.resolve(__dirname,'../build-r100')
const reports=path.join(__dirname,'results')
const live=process.env.R100_URL
const href=live?new URL('r100/',live).href:pathToFileURL(path.join(build,'Still-playing.html')).href
const digest=fs.readFileSync(path.join(reports,'takes.csv'),'utf8').trim().split('\n').slice(1).map(s=>s.split(',').at(-1))
async function review(browser){
  const ctx=await browser.newContext({offline:!live,permissions:[],acceptDownloads:true})
  const page=await ctx.newPage(),errors=[]
  page.setDefaultTimeout(5000)
  page.on('pageerror',e=>errors.push(e.message))
  page.on('console',e=>{if(e.type()==='error')errors.push(e.text())})
  await page.addInitScript(()=>{
    function forbidden(){window.unexpected=true;throw Error('No device requests')}
    window.AudioContext=window.webkitAudioContext=window.Audio=forbidden
    navigator.requestMIDIAccess=forbidden
    if(navigator.mediaDevices)navigator.mediaDevices.getUserMedia=forbidden
    HTMLMediaElement.prototype.play=forbidden
    const original=WebAssembly.instantiate
    WebAssembly.instantiate=async(...args)=>{
      const result=await original(...args)
      if(result.instance?.exports?.begin_take) window.engine=result.instance.exports
      return result
    }
  })
  const loc=s=>page.locator(s)
  const click=s=>page.click(s)
  const label=s=>loc(s).innerText()
  const take=i=>click('[data-take="'+i+'"]')
  const shot=name=>page.screenshot({path:path.join(build,name+'.png'),fullPage:true})
  const wait=(s,v)=>page.waitForFunction(([s,v])=>document.querySelector(s).innerText.includes(v),[s,v])
  const ready=async()=>{
    await page.waitForSelector('#play:enabled')
    assert(!await loc('#error').isVisible())
    await page.evaluate(()=>document.fonts.ready)
    assert.equal(await loc('.lamp').count(),55)
    assert.equal(await loc('.track').count(),5)
    assert.equal(await label('#badge'),'Ready')
    assert.equal(await label('#sound'),'Enable sound')
  }
  async function bounds(selector='button,a'){
    assert.ok(await page.evaluate(selector=>document.documentElement.scrollWidth<=innerWidth &&
      [...document.querySelectorAll(selector)].filter(e=>e.getClientRects().length).every(e=>{
        const r=e.getBoundingClientRect()
        return r.left>=0 && r.right<=innerWidth+1
      }),selector), 'Overflow at '+page.viewportSize().width)
  }
  if(live){
    await page.goto(live)
    await page.waitForSelector('#still:visible')
    for(const width of [1440,1366,1191,1175,1071,995,620,480,390,320]){
      await page.setViewportSize({width,height:820})
      await bounds('header a,header button') // the workbench matrix has its own horizontal scroll
    }
    await click('#still')
  }else await page.goto(href)
  await ready()
  assert.equal(page.url(),href)
  assert.equal(await loc('#offline').isVisible(),Boolean(live))
  assert.equal(await loc('.brand').getAttribute('href'),'/minimidi')
  for(const w of [1366,981,781,641,480,390,320]){
    await page.setViewportSize({width:w,height:820})
    await bounds()
    if(w===1366||w===320)await shot('first-'+w)
  }
  if(!live){
    for(let i=0;i<6;i++){
      const actual=await page.evaluate(async i=>{
        const x=window.engine, bytes=new Uint8Array(8000*324)
        if(!x.begin_take(i))throw Error('bank')
        for(let k=0;k<8000;k+=50){
          const p=x.advance(50)
          bytes.set(new Uint8Array(x.memory.buffer,p,50*324),k*324)
        }
        const result=await crypto.subtle.digest('SHA-256',bytes)
        return Array.from(new Uint8Array(result),v=>v.toString(16).padStart(2,'0')).join('')
      },i)
      assert.equal(actual,digest[i])
    }
    console.log('All six Chromium responses match native PCM, gates, sessions and lamp bytes.')
    await page.reload()
    await ready()
  }
  await click('#play')
  await wait('#stale','2')
  assert.equal(await label('#page'),'Offline')
  assert.equal(await label('.track:first-child b'),'Out')
  await page.keyboard.press('Escape')
  await wait('#badge','Panic')
  assert.equal(await label('#session'),'APC out')
  assert.equal(await label('#stale'),'2')
  await click('#record')
  await wait('#story','Record refused')
  await shot('panic-320')
  await page.setViewportSize({width:1366,height:890})
  await click('#play')
  await wait('#stale','2')
  await wait('#scene','Scene B')
  await shot('pull')
  await wait('#late','2')
  assert.equal(await label('#session'),'APC 49')
  assert.equal(await label('.track:first-child b'),'D4')
  for(const [i,name] of [[1,'Guest 51'],[2,'PC 53'],[3,'APC 33']]){
    await take(i)
    await wait('#stale',i===3?'32':'2')
    await wait('#late','2')
    assert.equal(await label('#session'),name)
    assert.equal(await label('#scene'),'Scene B')
  }
  await take(4)
  await wait('#scene','Scene B')
  assert.equal(await label('#stale'),'0')
  await take(5)
  await wait('#badge','Panic')
  await wait('#story','Record refused')
  assert.equal(await label('#scene'),'Stopped')
  assert.equal(await loc('.note.active').count(),0)
  await click('#record')
  await wait('#story','Record refused')
  await take(0)
  assert.equal(await label('#badge'),'Panic')
  await click('#play')
  await wait('#badge','Live')
  await click('#panic')
  await wait('#badge','Panic')
  await click('#play')
  await click('#play')
  assert.equal(await label('#badge'),'Ready')
  await click('summary')
  for(const [id,file] of [['events','events.csv'],['tests','sessions.csv'],['digests','takes.csv']]){
    const [download]=await Promise.all([page.waitForEvent('download'),click('#'+id)])
    assert.ok(fs.readFileSync(await download.path()).equals(fs.readFileSync(path.join(reports,file))))
  }
  assert(!await page.evaluate(()=>window.unexpected))
  assert.deepEqual(errors,[])
  await ctx.close()
  console.log('PASS',href,'layouts, six takes, consent, panel loss, stale, remount, Panic, Record, fresh Play and downloads')
}
;(async()=>{
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-background-networking']})
  try{await review(browser)}finally{await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1})
