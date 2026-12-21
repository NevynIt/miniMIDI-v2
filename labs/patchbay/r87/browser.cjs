const {chromium}=require('playwright')
const fs=require('node:fs')
const path=require('node:path')
const {pathToFileURL}=require('node:url')
const assert=require('node:assert/strict')
const build=path.resolve(__dirname,'../build-r87')
const source=path.join(build,'FirstKeys.html')
const base=process.env.R87_URL
const csv=fs.readFileSync(path.resolve(__dirname,'results/summary.csv'),'utf8')
const recipe=fs.readFileSync(path.resolve(__dirname,'replay.json'),'utf8')
const data=JSON.parse(recipe)
const expected=Object.fromEntries(csv.trim().split('\n').slice(1).map(row=>{
  const cols=row.split(',')
  return [cols[0],cols.at(-1)]
}))

async function audit(browser, live) {
  const ctx=await browser.newContext({viewport:{width:1366,height:960},acceptDownloads:true,
    offline:!live,permissions:[]})
  const page=await ctx.newPage()
  const errors=[]
  page.setDefaultTimeout(4500)
  page.on('pageerror',e=>{errors.push(e.message);console.error(e.message)})
  page.on('requestfailed',r=>errors.push(r.url()))
  await page.addInitScript(()=>{
    const deny=()=>{window.forbidden=true;throw Error('Host I/O forbidden')}
    window.AudioContext=window.webkitAudioContext=window.Audio=deny
    HTMLMediaElement.prototype.play=deny
    navigator.requestMIDIAccess=deny
    if(navigator.mediaDevices) navigator.mediaDevices.getUserMedia=deny
  })
  const loc=s=>page.locator(s)
  const click=s=>loc(s).click()
  const text=s=>loc(s).innerText()
  const key=(s,k='C4')=>page.getByRole('button',{name:s+' '+k,exact:true})
  const lamp=()=>loc('.channels .lit').allTextContents()
  const pick=async n=>loc('#preset').selectOption(String(n))
  const shot=async n=>page.screenshot({path:path.join(build,n+'.png'),fullPage:true})
  const download=async (id,bytes)=>{
    const [file]=await Promise.all([page.waitForEvent('download'),click('#'+id)])
    assert.deepEqual(fs.readFileSync(await file.path()),Buffer.from(bytes))
  }
  if(live) {
    await page.route(new URL('/minimidi',base).href,r=>r.fulfill({body:'Labs index'}))
    await page.goto(base)
    assert.equal(await loc('#first-keys').getAttribute('href'),'./r87/')
    assert.equal(await loc('#unison').getAttribute('href'),'./r75/')
    assert.equal(await loc('#release').getAttribute('href'),'./r77/')
    for(const width of [1440,980,800,760,522,450,390,320]) {
      await page.setViewportSize({width,height:900})
      assert(await loc('#first-keys').isVisible())
      assert(await loc('.bar').evaluate(el=>el.scrollWidth<=el.clientWidth+1),'Editor bar '+width)
    }
    await page.setViewportSize({width:1366,height:960})
    await click('#first-keys')
    await page.waitForURL(new URL('r87/',base).href)
    await download('offline',fs.readFileSync(source))
    await click('#back')
    await page.waitForURL(base)
    await page.waitForFunction(()=>document.querySelector('#status')?.textContent==='WASM ready')
    await page.goto(new URL('r87/',base).href)
  } else {
    await page.goto(pathToFileURL(source).href)
    assert(await loc('#offline').isHidden())
  }
  await page.evaluate(()=>document.fonts.ready)
  await shot(live?'served':'desktop')
  assert.equal(await text('#streams'),'10')
  assert.equal(await loc('#cables path').count(),8)
  const digital=await page.evaluate(async plan=>{
    const api=new WebAssembly.Instance(model).exports
    api._initialize()
    const u=new Uint32Array(api.memory.buffer),i=api.inputs()/4
    const signed=new Int32Array(api.memory.buffer), sums={}
    for(const [name,score] of Object.entries(plan.cases)){
      const pcm=new Int16Array(score.frames)
      const actions=new Map(score.actions.map(([frame,...v])=>[frame,v]))
      let index=0
      for(let f=0;f<score.frames;f+=32){
        const [op,v]=actions.get(f)||[0,0]
        u.set([op,v,32,0],i)
        while(index<score.midi.length && score.midi[index][0]<f+32) {
          const [frame,s,...m]=score.midi[index++]
          u.set([s,frame-f,...m],i+4+5*u[i+3]++)
        }
        const offset=api.step()/4
        if(!offset) throw Error(name+' at '+f)
        pcm.set(signed.subarray(offset+32,offset+64),f)
      }
      sums[name]=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',pcm)))
        .map(n=>n.toString(16).padStart(2,'0')).join('')
    }
    return sums
  },data)
  assert.deepEqual(digital,expected)
  await page.keyboard.down('a')
  await page.keyboard.down('l')
  assert.deepEqual(await lamp(),['3','16'])
  assert.match(await text('#voices'),/^2 voices/)
  await shot('held')
  await click('#keysA .plug')
  assert.deepEqual(await lamp(),['3'])
  assert.match(await text('#voices'),/^1 voice/)
  await page.keyboard.up('a')
  await click('#keysA .plug')
  assert.deepEqual(await lamp(),['3'])
  await page.keyboard.up('l')
  assert.deepEqual(await lamp(),[])
  await key('A','C♯4').click()
  await click('#keysA .pedal')
  await key('A','C♯4').click()
  assert.match(await text('#voices'),/1 sustained/)
  await click('#mute')
  assert.equal(await text('#level'),'Muted')
  assert.deepEqual(await lamp(),['16'])
  await shot('muted')
  await click('#mute')
  assert.match(await text('#level'),/Peak [1-9]/)
  await click('#keysA .pedal')
  assert.equal(await text('#level'),'Digital zero')
  await loc('#keysB select').selectOption('9')
  await key('B').click()
  assert.deepEqual(await lamp(),['9'])
  await click('#keysB .plug')
  assert.deepEqual(await lamp(),[])
  await click('#keysB .plug')
  await key('A').click()
  await click('#keysA .pedal')
  await click('#stage')
  await key('A').click()
  await click('#keysA .pedal')
  assert.match(await text('#count'),/Offline · 1 note/)
  await shot('unplugged')
  await click('#stage')
  assert.deepEqual(await lamp(),[])
  await click('summary')
  assert.equal(await loc('#lines tr').filter({hasText:'Reconnect'}).count(),2)
  await click('summary')
  await page.keyboard.down('l')
  await page.evaluate(()=>window.dispatchEvent(new Event('blur')))
  await page.keyboard.up('l')
  assert.equal(await text('#level'),'Digital zero')
  for(const [preset,streams,local,stage] of [[1,3,1,1],[2,3,0,2],[4,3,2,2],[3,0,0,0],[5,10,2,2]]){
    await pick(preset)
    await key('A').click()
    await key('B').click()
    assert.equal(+await text('#streams'),streams)
    assert.equal(parseInt(await text('#voices')),local)
    assert.equal((await lamp()).length,stage)
    if(preset===1) assert.equal(await text('#cable'),'USB 2')
    if(preset===4) assert.equal(await text('#level'),'Muted')
    if(preset===3){
      await click('#stage')
      await click('#stage')
      assert.equal(await loc('#cables path').count(),0)
      assert.equal(await text('#level'),'Digital zero')
      await shot('empty')
    }
    if(preset===5) assert.match(await text('#why'),/Invalid/)
  }
  await page.keyboard.press('Escape')
  assert.equal(await text('#panic'),'Resume')
  assert.equal(await text('#level'),'Digital zero')
  assert.deepEqual(await lamp(),[])
  await click('#panic')
  assert.equal(await text('#panic'),'Panic')
  await click('#reset')
  await click('#demo')
  await click('#panic')
  assert.equal(await text('#panic'),'Resume')
  await click('#panic')
  await click('#demo')
  await page.waitForFunction(()=>document.querySelector('#compareTitle').textContent.includes('2,816'))
  assert.match(await text('#count'),/Offline/)
  await page.waitForFunction(()=>document.querySelector('#compareTitle').textContent.includes('32,736'),null,{timeout:8500})
  assert.equal(await text('#loose'),'1')
  assert.equal(await text('#fixed'),'0')
  await shot('test')
  await download('summary',csv)
  await download('recipe',recipe)
  await click('#reset')
  await key('A').click()
  await key('B').click()
  await click('summary')
  for(const width of [1440,1050,980,920,855,851,850,810,765,721,720,640,520,430,390,386,375,350,320]){
    await page.setViewportSize({width,height:860})
    await page.evaluate(()=>new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r))))
    const bad=await page.evaluate(()=>{
      const broken=[...document.querySelectorAll('header, .piano,.toolbar,.head,.readout,.channels,.rig,.console, .intro, .foot')]
        .filter(el=>el.scrollWidth>el.clientWidth+1).map(el=>el.className)
      if(document.body.scrollWidth>innerWidth) broken.push('page')
      for(const path of document.querySelectorAll('#cables path')){
        const box=document.querySelector('#cables').getBoundingClientRect()
        for(const t of [0,path.getTotalLength()]){
          const p=path.getPointAtLength(t)
          if(!Array.from(document.querySelectorAll('.jack')).some(el=>{
            const b=el.getBoundingClientRect()
            return Math.hypot((b.x+b.width/2)-(p.x+box.x),(b.y+b.height/2)-(p.y+box.y))<2
          })) broken.push('cable end')
        }
      }
      return broken
    })
    if([320,390,721,850].includes(width)) await shot('width'+width)
    assert.deepEqual(bad,[],width+'px '+bad)
  }
  await key('B').click()
  assert.deepEqual(await lamp(),['16'])
  await click('#mute')
  await shot('narrow-muted')
  assert(!await page.evaluate(()=>window.forbidden))
  if(live){
    await click('.brand svg')
    await page.waitForURL(new URL('/minimidi',base).href)
    await page.goto(new URL('r87/',base).href)
    await loc('.brand').focus()
    await page.keyboard.press('Enter')
    await page.waitForURL(new URL('/minimidi',base).href)
  }
  assert.deepEqual(errors,[])
  await ctx.close()
  console.log((live?'Hosted':'Offline')+' · 28 PCM digests, controls, 19 widths, logs, downloads, no device APIs.')
}
;(async()=>{
  const browser=await chromium.launch({args:['--mute-audio','--disable-background-networking']})
  try { await audit(browser,!!base) }
  finally {await browser.close()}
})().catch(err=>{console.error(err);process.exit(1)})
