const assert = require('node:assert/strict')
const fs = require('node:fs')
const {pathToFileURL} = require('node:url')
const {chromium} = require('playwright')
const out = '../build/r21/'
const doc = out+'Stack.html'
const local = 'http://127.0.0.1:8106/minimidi/virtual-rig/r21/'

// Offline, empty permissions and no media constructors. No server, other
// clients, browser audio service, audio file, device or application page.
async function test(browser) {
  const c = await browser.newContext({offline:true,serviceWorkers:'block',permissions:[],
    viewport:{width:1366,height:960}})
  const p = await c.newPage()
  const errors = [], external = []
  p.on('pageerror',e=>errors.push(e.message))
  p.on('console',m=>{ if(m.type()==='error') errors.push(m.text()) })
  await p.addInitScript(()=>{
    window.blocked = []
    function forbid() { window.blocked.push('forbidden API'); throw Error('Forbidden API') }
    for (const prop of ['Audio','AudioContext','webkitAudioContext','OfflineAudioContext','RTCPeerConnection','WebSocket','SharedWorker']) {
      Object.defineProperty(window,prop,{value:forbid})
    }
    for (const prop of ['mediaDevices','requestMIDIAccess','usb','serial','hid','bluetooth']) {
      Object.defineProperty(navigator,prop,{get:forbid})
    }
    HTMLMediaElement.prototype.play=forbid
    window.peers=[]
    const Native=WebAssembly.Instance
    WebAssembly.Instance=class extends Native {
      constructor(...args) {
        super(...args)
        window.peers.push(this.exports.memory)
      }
    }
  })
  // Fulfil the nested Labs view and index in memory. All else denied.
  await p.route(/^https?:/,route=>{
    const url=route.request().url()
    if(url===local) return route.fulfill({path:doc,contentType:'text/html'})
    if(url==='http://127.0.0.1:8106/minimidi') return route.fulfill({contentType:'text/html',body:'Index fixture'})
    external.push(url)
    return route.abort()
  })
  p.setDefaultTimeout(4500)
  const ready=()=>p.waitForSelector('body[data-ready]')
  const content=sel=>p.locator(sel).innerText()
  const click=sel=>p.locator(sel).click()
  const select=(sel,value)=>p.locator(sel).selectOption(value)
  async function change(action) {
    const old=await p.getAttribute('body','data-ready')
    await action()
    await p.waitForSelector('body[data-ready]:not([data-ready="'+old+'"])')
  }
  async function slot(n) {
    await p.fill('#slot',String(n))
    await p.press('#slot','Enter')
    assert.equal(await content('#frame'),'Frame '+(n*32).toLocaleString('en-US'))
  }
  async function value(sel,v) {
    await p.fill(sel,String(v))
    await change(()=>p.press(sel,'Tab'))
  }
  const lit=()=>p.locator('#pads .on').count()
  const fault=v=>change(()=>select('#fault',v))
  const lead=n=>change(()=>click('#lead [data-n="'+n+'"]'))
  const widths=[350,390,768,1024,1366]
  await p.goto(pathToFileURL(doc).href)
  await ready()
  assert.match(await content('#observed'),/Matches R02 · 4 takes/)
  assert.equal(await p.evaluate(()=>new Set(peers).size),3)
  assert.equal(await lit(),4)
  assert(await p.locator('#strip .on').count()>0)
  assert.equal(await p.locator('#strip i').count(),22)
  assert.equal(await p.locator('#pads i').count(),40)
  assert.match(await p.getAttribute('#oled','aria-label'),/D3 D4 A4 F5/)
  for(const canvas of ['#roll','#wave','#oled'])
    assert(await p.locator(canvas).evaluate(el=>el.getContext('2d').getImageData(0,0,el.width,el.height).data.some(Boolean)))
  await p.screenshot({path:out+'clean.png',fullPage:true})
  await slot(600)
  assert.equal(await lit(),0)
  assert.equal(await content('#held'),'1 held')
  assert.deepEqual(await p.locator('#hops b').allTextContents(),['600','603','606'])
  await click('#hops button:nth-child(2)')
  assert.equal(await p.inputValue('#slot'),'603')
  await click('#hops button:nth-child(3)')
  assert.equal(await p.inputValue('#slot'),'606')
  assert.equal(await lit(),1)
  await click('#prev')
  assert.equal(await lit(),0)
  await click('#next')
  assert.equal(await lit(),1)
  await click('#zoom [data-n="12"]')
  const box=await p.locator('#scrub').boundingBox()
  await p.mouse.click(box.x+box.width*.84,box.y+13)
  assert.equal(await p.inputValue('#slot'),'610')
  await p.press('#scrub','ArrowRight')
  assert.equal(await p.inputValue('#slot'),'611')
  await click('#zoom [data-n="7500"]')
  await click('#scan')
  await p.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))))
  assert(+await p.inputValue('#slot')>611)
  await click('#scan')
  assert.equal(await p.getAttribute('#scan','aria-pressed'),'false')
  await slot(3225)
  const ties=await p.locator('#log [aria-current]').allInnerTexts()
  assert.match(ties[0],/Note off/)
  assert.match(ties[1],/Note on/)
  await fault('slow')
  await lead(1)
  assert.match(await content('#observed'),/Matches R02 · 3 takes/)
  assert.match(await content('#numbers'),/731 \/ 731 \/ 1,457/)
  await click('#jump')
  assert.equal(await p.inputValue('#slot'),'662')
  await click('#finish')
  assert.equal(await p.locator('#bStats strong').first().innerText(),'62')
  await lead(2)
  assert.equal(await content('#diff'),'PCM and tags match clean run')
  await fault('drop')
  assert.deepEqual(await p.locator('#hops b').allTextContents(),['1490','Skipped','Skipped'])
  assert.equal(await content('#held'),'1 held')
  assert.match(await content('#diff'),/3,848 changed tags/)
  await fault('restartC')
  await slot(1490)
  assert.deepEqual(await p.locator('#hops b').allTextContents(),['1490','1493','No tag'])
  await slot(1400)
  assert.match(await content('#observed'),/Matches R23/)
  assert.match(await content('#numbers'),/64,224/)
  assert.equal(await content('#route'),'Aligned dry')
  await p.screenshot({path:out+'restart.png',fullPage:true})
  await click('#log [data-k="1725"]')
  assert.equal(await content('#route'),'Wet return')
  await fault('restartB')
  assert.equal(await content('#held'),'0 held')
  assert.match(await content('#numbers'),/23 \/ 23/)
  await fault('stale')
  await click('#finish')
  assert.equal(await content('#route'),'Aligned dry')
  assert.match(await content('#numbers'),/No return/)
  await fault('clean')
  await change(()=>select('#score','1'))
  assert.match(await content('#numbers'),/9 \/ 9/)
  assert.equal(await lit(),3)
  assert.equal(await p.getAttribute('#pads','aria-label'),'Lit pads 0, 2, 4')
  await slot(1146)
  assert.equal(await lit(),0)
  const download=p.waitForEvent('download')
  await click('#export')
  const csv=fs.readFileSync(await (await download).path(),'utf8').trim().split('\n')
  assert.equal(csv.length,19)
  assert.equal(csv[1],'600,19200,B,Note on,60 · velocity 96')
  console.log('Offline Chromium traces, three memories, OLED, 22 pixels, 40 pads, cursor, faults and CSV passed')
  await change(()=>click('#reset'))
  await change(()=>select('#profile','2'))
  assert.match(await content('#limit'),/7,500 slots/)
  await change(()=>click('#fitted'))
  assert.match(await content('#limit'),/1,515 slots/)
  await click('#delays summary')
  await lead(1)
  await change(()=>click('#load'))
  assert.match(await content('#numbers'),/492 \/ 214 \/ 111/)
  await change(()=>click('#fitted'))
  assert.match(await content('#numbers'),/732 \/ 214 \/ 111/)
  await value('#waitB',391)
  assert.match(await content('#numbers'),/62 \/ 7,500 \/ 0/)
  await value('#waitC',1888)
  assert.equal(await p.inputValue('#waitC'),'1800')
  await change(()=>click('#reset'))
  await fault('restartC')
  await click('#notes summary')
  for(const width of widths) {
    await p.setViewportSize({width,height:820})
    await p.evaluate(()=>new Promise(resolve=>requestAnimationFrame(resolve)))
    const overflow=await p.evaluate(()=>[...document.querySelectorAll('body,section,article,.face,.toolbar,.stats,details,button,.caption,dl>div')]
      .filter(el=>el.clientWidth && el.scrollWidth>el.clientWidth+1).map(el=>[el.tagName,el.id,el.className,el.scrollWidth,el.clientWidth]))
    assert.deepEqual(overflow,[],'overflow at '+width+' '+JSON.stringify(overflow))
    if(width===390||width===768) await p.screenshot({path:out+'width'+width+'.png',fullPage:true})
  }
  assert.deepEqual(await p.evaluate(()=>window.blocked),[])
  assert.equal(await p.locator('audio,video,iframe').count(),0)
  for(const mouse of [true,false]) {
    await p.goto(local)
    await ready()
    const brand=p.getByRole('link',{name:'miniMIDI Labs'})
    assert.match(await brand.innerText(),/miniMIDI/)
    if(mouse) await brand.locator('svg').click()
    else await brand.press('Enter')
    await p.waitForURL('http://127.0.0.1:8106/minimidi')
    assert.equal(await content('body'),'Index fixture')
  }
  assert.deepEqual(external,[])
  assert.deepEqual(errors,[])
  console.log('Profiles, PSRAM removal, contention, widths',widths,'and Labs link passed. No media or external requests.')
  await c.close()
}

;(async()=>{
  const b=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input',
    '--disable-background-networking','--disable-component-update','--no-first-run']})
  try { console.log('Chromium',b.version()); await test(b) }
  finally {await b.close()}
})().catch(err=>{console.error(err);process.exitCode=1})
