// Playwright digital capture. No physical sinks, MIDI, remote hosts or inputs.
const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const fs=require('node:fs')
const root=new URL(process.argv[2]||'http://localhost:8101/')
const files='build-r132/'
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
  const click=id=>page.click('#'+id)
  const ready=async()=>{
    await page.waitForSelector('main:not([inert])')
    assert.deepEqual(errors,[])
    assert.equal(await value('name'),'Felt Organ')
    assert.equal(await page.locator('#pages .shared').count(),2)
    assert.equal(await page.locator('#pages .selected').count(),1)
    assert.equal(await page.evaluate(()=>played.length),0)
  }
  const layout=async()=>{
    const overflow=await page.evaluate(()=>[document.documentElement,...document.querySelectorAll('button,main,section,header,.shelf,.memory')].filter(e=>e.scrollWidth>e.clientWidth+1).map(e=>[e.id||e.tagName,e.scrollWidth,e.clientWidth]))
    assert.deepEqual(overflow,[])
  }
  await page.goto(new URL('demos.html',root).href)
  await page.click('[href="atlas.html"]')
  await ready()
  await page.screenshot({path:files+'atlas-'+width+'.png',fullPage:true})
  await layout()
  assert.match(await value('soundToggle'),/Enable sound/)
  await click('soundToggle')
  await click('play')
  await page.waitForFunction(()=>played.length===1)
  assert.deepEqual(await page.evaluate(()=>played[0]),{hash:0xb6cea7ac,length:240000,peak:4005,hz:48000})
  assert.equal(await page.evaluate(()=>buses.length===1 && buses[0].gain.value===1),true)
  if(width===1280){
    await page.waitForFunction(()=>document.querySelector('#ownership').textContent.includes('Neon Brass'))
    assert.match(await value('ownership'),/3 × Felt Organ/)
    await page.waitForFunction(()=>document.getElementById('badge').textContent==='Returned')
    assert.equal(await value('evictions'),'193')
    assert.equal(await value('hits'),'3')
    assert.equal(await value('loads'),'257')
  }
  await click('soundToggle')
  assert.equal(await page.evaluate(()=>!labSound.enabled && buses.every(x=>x.gain.value===0)),true)
  await click('panic')
  await page.reload()
  await ready()
  await click('soundToggle')
  await page.reload()
  await ready()
  assert.match(await value('soundToggle'),/Mute sound/)
  await click('hold')
  await click('swap')
  assert.equal(await value('name'),'Neon Brass')
  assert.match(await value('ownership'),/3 × Felt Organ/)
  await page.keyboard.down('d')
  await page.waitForFunction(()=>+document.getElementById('voices').textContent>=4)
  await page.keyboard.up('d')
  await click('bad')
  assert.equal(await value('badge'),'Rejected')
  assert.equal(await value('name'),'Neon Brass')
  assert.match(await value('ownership'),/3 × Felt Organ/)
  await page.waitForFunction(()=>played.some(x=>x.peak>0))
  if(width!==320){
    const fill=async()=>{
      await click('tour')
      await page.waitForFunction(()=>document.getElementById('badge').textContent==='Pool full')
      assert.equal(await value('size'),'64 / 64 KiB')
    }
    await fill()
    await page.screenshot({path:files+'full-'+width+'.png',fullPage:true})
    assert.match(await value('ownership'),/3 × Felt Organ/)
    await click('return')
    assert.equal(await value('badge'),'Cache hit')
    await click('hold')
    await page.waitForFunction(()=>+document.getElementById('voices').textContent===0)
    await fill()
    const before=Number(await value('loads'))
    await click('return')
    assert.equal(+await value('loads'),before+1)
    assert.equal(await value('name'),'Felt Organ')
    assert.match(await value('message'),/Evicted/)
  }
  const titles=new Set()
  for(let bank=0;bank<16;bank++){
    await page.locator('#banks button').nth(bank).click()
    for(const s of await page.locator('#sounds button').evaluateAll(all=>all.map(b=>b.ariaLabel)))titles.add(s)
  }
  assert.equal(titles.size,128)
  await page.locator('#sounds button').last().click()
  assert.equal(await value('name'),'Neon Brass')
  await click('panic')
  assert.equal(await value('voices'),'0')
  await page.click('.wiring summary')
  assert.equal(await page.locator('#links [aria-pressed=true]').count(),7)
  const finalLink=page.locator('#links button').last()
  await finalLink.click()
  assert.equal(await value('name'),'Neon Pipe')
  assert.equal(await page.locator('#links [aria-pressed=true]').count(),6)
  await finalLink.click()
  assert.equal(await value('name'),'Neon Brass')
  await page.click('main > details > summary')
  await layout()
  assert.deepEqual(errors,[])
  assert.equal(await page.locator('#aTop i').count(),126)
  assert.equal(await page.locator('#aTop .late').count(),0)
  assert.equal(await page.locator('#aBottom .late').count(),10)
  await click('a16')
  assert.deepEqual(await page.evaluate(()=>played.at(-1)),{hash:0xe19180ef,length:768000,peak:4748,hz:48000})
  await click('aJump')
  await page.waitForFunction(()=>parseFloat(document.getElementById('aTime').textContent)>2.6)
  await click('a32')
  assert.deepEqual(await page.evaluate(()=>played.at(-1)),{hash:0x972f14f3,length:768000,peak:4748,hz:48000})
  assert.ok(parseFloat(await value('aTime'))>2.6)
  await page.locator('#alpha').screenshot({path:files+'replay-'+width+'.png'})
  await click('soundToggle')
  assert.equal(await page.evaluate(()=>!labSound.enabled && buses.every(x=>x.gain.value===0)),true)
  await click('aStop')
  assert.equal(await value('aTime'),'0.00 / 16 s')
  await layout()
  assert.deepEqual(errors,[])
  console.log(width+'px · R133 matched both 768,000-sample takes, switched in place, muted and stopped')
  await page.locator('.brand a').press('Enter')
  await page.waitForURL(new URL('/minimidi',root).href)
  console.log(width+'px · 128 labels, FM reroute, exact concert hash, opt-in and mute, held chord, keys, rejected object, panic, layout and menu passed'+(width===320?'':' · two pool tours passed'))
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
