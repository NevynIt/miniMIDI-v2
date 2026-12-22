// Functional tests run without any AudioContext. The opt-in monitor has
// separate coverage in ../tests/sound.cjs using a silent browser output.
const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const fs=require('node:fs')
const path=require('node:path')
const {pathToFileURL}=require('node:url')
const build=path.resolve(__dirname,'../build-r130')
const reports=path.join(__dirname,'results')
const live=process.env.R130_URL
const href=live?new URL('r130/',live).href:pathToFileURL(path.join(build,'Reflections.html')).href
const digest=fs.readFileSync(path.join(reports,'takes.csv'),'utf8').trim().split('\n').slice(1).map(s=>s.split(',').at(-1))
async function review(browser){
  const ctx=await browser.newContext({offline:!live,permissions:[],acceptDownloads:true})
  const page=await ctx.newPage(),errors=[]
  page.setDefaultTimeout(7500)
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
      if(result.instance?.exports?.begin_take)window.engine=result.instance.exports
      return result
    }
  })
  const loc=s=>page.locator(s), click=s=>page.click(s)
  const label=s=>loc(s).innerText()
  const shot=name=>page.screenshot({path:path.join(build,name+'.png'),fullPage:true})
  const wait=(s,v)=>page.waitForFunction(([s,v])=>document.querySelector(s).innerText.includes(v),[s,v])
  const ready=async()=>{
    await page.waitForSelector('#play:enabled')
    assert(!await loc('#error').isVisible())
    await page.evaluate(()=>document.fonts.ready)
    assert.equal(await label('#sound'),'Enable sound')
  }
  async function bounds(selector='button,a'){
    const bad=await page.evaluate(selector=>{
      const errors=[]
      if(document.documentElement.scrollWidth>innerWidth)errors.push('document')
      for(const el of document.querySelectorAll(selector)){
        if(!el.getClientRects().length)continue
        const rect=el.getBoundingClientRect()
        if(rect.left<0||rect.right>innerWidth+1||el.scrollWidth>el.clientWidth+1)errors.push(el.innerText)
      }
      return errors
    },selector)
    assert.deepEqual(bad,[], 'Overflow at '+page.viewportSize().width+' '+bad.join(' '))
  }
  const jump=value=>loc('#seek').evaluate((el,n)=>{
    el.value=n
    el.dispatchEvent(new Event('input',{bubbles:true}))
  },value)
  if(live){
    await page.goto(live)
    await page.waitForSelector('#reflections:visible')
    for(const width of [1680,1571,1440,1366,1341,1191,1175,1071,995,748,620,480,390,320]){
      await page.setViewportSize({width,height:820})
      await bounds('header a,header button')
    }
    await click('#reflections')
  }else await page.goto(href)
  await ready()
  assert.equal(page.url(),href)
  assert.equal(await loc('#offline').isVisible(),Boolean(live))
  assert.equal(await loc('.brand').getAttribute('href'),'/minimidi')
  assert.equal(await label('#time'),'0.000 s')
  for(const w of [1366,981,931,781,746,641,520,480,390,320]){
    await page.setViewportSize({width:w,height:820})
    await bounds()
    if(w===1366||w===320)await shot('first-'+w)
  }
  await page.setViewportSize({width:1180,height:840})
  if(!live){
    for(let i=0;i<4;i++){
      const actual=await page.evaluate(async i=>{
        const x=window.engine, bytes=new Uint8Array(16000*1168)
        if(!x.begin_take(i))throw Error('bank')
        for(let k=0;k<16000;k+=50){
          const p=x.advance(50)
          if(!p)throw Error('render')
          bytes.set(new Uint8Array(x.memory.buffer,p,50*1168),k*1168)
        }
        if(!x.silence()||x.advance(1))throw Error('Panic')
        const result=await crypto.subtle.digest('SHA-256',bytes)
        return Array.from(new Uint8Array(result),v=>v.toString(16).padStart(2,'0')).join('')
      },i)
      assert.equal(actual,digest[i])
    }
    console.log('All four Chromium responses match native samples and lane telemetry.')
  }
  await jump(6049)
  await loc('#seek').focus()
  await page.keyboard.press('ArrowRight')
  assert.equal(await loc('#seek').inputValue(),'6050')
  await wait('#frame','6,050')
  await click('#play')
  await wait('#play','Pause')
  await page.waitForTimeout(120)
  await click('#play')
  assert.ok(Number(await loc('#seek').inputValue())>6050)
  await click('#rewind')
  assert.equal(await loc('#seek').inputValue(),'0')
  for(const mode of [0,2,3]){
    await click('[data-take="'+mode+'"]')
    await ready()
    assert.equal(await label('#metric'),['0','125 ms','8.626 s','255 ms'][mode])
    assert.equal(await loc('#seek').inputValue(),String([0,0,384000,660000][mode]))
    if(mode===0){
      await jump(675840)
      assert.match(await label('#frame'),/L 3202 +R 3202 +Δ 0/)
    }
    if(mode===2){
      await jump(414833)
      assert.match(await label('#frame'),/L 0 +R -697 +Δ -697/)
    }
  }
  await jump(675840)
  await wait('#story','rejected')
  assert.match(await label('#frame'),/L 0 +R 0 +Δ 0/)
  await shot('fault')
  await click('[data-out="0"]')
  assert.match(await label('#frame'),/M 4019/)
  await shot('main')
  await click('#play')
  await page.keyboard.press('Escape')
  await wait('#story','Panic')
  await click('[data-out="1"]')
  await wait('#story','Panic')
  await click('#halo')
  await ready()
  await wait('#story','Panic')
  await click('#play')
  await wait('#play','Pause')
  await click('#play')
  assert.equal(await label('#metric'),'0')
  for(const i of [1,2,3,0])await click('[data-out="'+i+'"]')
  await click('[data-shift="1"]')
  assert.equal(await label('#metric'),'345')
  await shot('late')
  for(const width of [1000,746,630,395,320]){
    await page.setViewportSize({width,height:820})
    await bounds()
  }
  await click('[data-shift="0"]')
  assert.equal(await label('#metric'),'0')
  await click('#reed')
  await ready()
  await click('summary')
  for(const [id,file] of [['trace','trace.csv'],['checks','probe.csv'],['takesFile','takes.csv'],['score','score.csv']]){
    const [download]=await Promise.all([page.waitForEvent('download'),click('#'+id)])
    assert.ok(fs.readFileSync(await download.path()).equals(fs.readFileSync(path.join(reports,file))))
  }
  if(live){
    const [download]=await Promise.all([page.waitForEvent('download'),click('#offline')])
    assert.ok(fs.readFileSync(await download.path()).equals(fs.readFileSync(path.join(build,'Reflections.html'))))
  }
  assert(!await page.evaluate(()=>window.unexpected))
  assert.deepEqual(errors,[])
  await ctx.close()
  console.log('PASS',href,'layout, seeking, bypass, echoes, octave, drop, boot, Halo, mono, slip, Panic and downloads')
}
;(async()=>{
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-background-networking']})
  try{await review(browser)}finally{await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1})
