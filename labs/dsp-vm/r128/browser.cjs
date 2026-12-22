// Playwright digital capture. No physical sinks, MIDI, remote hosts or inputs.
const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const fs=require('node:fs')
const root=new URL(process.argv[2]||'http://localhost:8101/')
const files='build-r128/'
async function run(browser,width){
  const page=await browser.newPage({viewport:{width,height:width>900?1024:880}})
  page.setDefaultTimeout(7500)
  const errors=[]
  page.on('pageerror',e=>errors.push(String(e)))
  page.on('response',r=>{if(r.status()>=400) errors.push(r.url())})
  await page.route('**/*',route=>{
    const u=route.request().url()
    if(u===new URL('/minimidi',root).href) return route.fulfill({body:'Menu'})
    if(u.startsWith(root.href))return route.continue()
    return route.abort()
  })
  await page.addInitScript(()=>{
    for(const key of ['requestMIDIAccess','mediaDevices','usb','serial'])
      Object.defineProperty(navigator,key,{value:undefined})
    window.played=[]
    window.buses=[]
    const connect=AudioNode.prototype.connect
    AudioNode.prototype.connect=function(node,...rest){
      if(node===this.context.destination){
        buses.push(this)
        const silent=this.context.createGain()
        silent.gain.value=0
        connect.call(silent,node)
        node=silent
      }
      return connect.call(this,node,...rest)
    }
    const start=AudioBufferSourceNode.prototype.start
    AudioBufferSourceNode.prototype.start=function(...args){
      const samples=this.buffer.getChannelData(0)
      let hash=2166136261,peak=0
      for(const sample of samples){
        const x=sample*32768
        hash=Math.imul(hash^(x&65535),16777619)>>>0
        peak=Math.max(peak,Math.abs(x))
      }
      played.push({hash,length:samples.length,peak,hz:this.buffer.sampleRate})
      start.apply(this,args)
    }
  })
  const value=id=>page.textContent('#'+id)
  const click=id=>page.click("#"+id)
  await page.goto(new URL('demos.html',root).href)
  await page.click('[href="pulse.html"]')
  await page.waitForSelector('main:not([inert])')
  assert.equal(await page.evaluate(()=>played.length),0)
  assert.match(await value('soundToggle'),/Enable sound/)
  await click('soundToggle')
  await click('play')
  await page.waitForFunction(()=>played.length>4 && played.some(b=>b.peak>0))
  const held=async()=>{
    assert.equal(await value('counter'),'3 held · 3 Reed attacks')
    assert.equal(await page.evaluate(()=>buses.length>0 && buses.every(x=>x.gain.value===1)),true)
  }
  await held()
  const layout=async()=>{
    assert.ok(await page.locator("#kickDepth").evaluate(x=>x.offsetWidth>230))
    const overflow=await page.evaluate(()=>[document.documentElement,...document.querySelectorAll('button,main,section,header,.graph,.display')].filter(e=>e.scrollWidth>e.clientWidth+1).map(e=>[e.id||e.tagName,e.scrollWidth,e.clientWidth]))
    assert.deepEqual(overflow,[])
  }
  await layout()
  await page.waitForFunction(()=>Number.parseFloat(document.querySelector('#clock').textContent)>1.3)
  await page.screenshot({path:files+'pulse-'+width+'.png',fullPage:true})
  await click('beat')
  await page.click('[data-mode="1"]')
  await page.keyboard.press('k')
  assert.equal(await value('hatNum'),'0')
  await page.click('[data-mode="2"]')
  await page.keyboard.press('h')
  assert.equal(await value('kickNum'),'0')
  await page.click('[data-mode="0"]')
  await page.locator('#kickDepth').fill('87')
  assert.equal(await value('kickNum'),'87')
  await click('peer')
  assert.equal(await value('kickNum'),'127')
  assert.equal(await value('hatNum'),'14')
  await click('hat')
  await click('kick')
  await click('hear')
  await held()
  await click('soundToggle')
  assert.equal(await page.evaluate(()=>buses.every(x=>x.gain.value===0)),true)
  await click('panic')
  assert.equal(await value('counter'),'0 held')
  await click('score')
  await page.waitForFunction(()=>document.querySelector('#title').textContent.startsWith('R99'))
  if(width===1280)await page.waitForFunction(()=>document.querySelector('#title').textContent==='Stopped')
  else await click('panic')
  await page.locator('details summary').first().click()
  await layout()
  assert.deepEqual(errors,[])
  await page.locator('.brand a').press('Enter')
  await page.waitForURL(new URL('/minimidi',root).href)
  console.log(width+'px · 3 held / 3 attacks through pad, slider, simulated Delta, both drum taps, mute, Panic, R99, layout and menu passed')
  await page.close()
}
;(async()=>{
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-background-networking']})
  try{for(const width of [1280,375,320]){
    if(fs.existsSync('/tmp/minimidi-watch-20261219/STOP'))throw Error('STOP')
    await run(browser,width)
  }}
  finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
