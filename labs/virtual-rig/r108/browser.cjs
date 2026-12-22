const assert = require('node:assert/strict')
const {chromium} = require('playwright')
const {existsSync, readFileSync} = require('node:fs')
const {pathToFileURL} = require('node:url')
const dir = 'build/r108/', prefix = '/minimidi/virtual-rig/'
const errors = []
function guard() {
  assert.ok(!existsSync('/tmp/minimidi-watch-20261219/STOP'),'STOP requested')
}

// No real device APIs. Intercept every destination edge in a meter with no
// outgoing connection. A silent sink and browser flags are additional guards.
function isolate() {
  const block = ()=>{ throw Error('Forbidden output or device request') }
  for(const name of ['usb','serial','hid','mediaDevices','requestMIDIAccess','bluetooth'])
    Object.defineProperty(navigator,name,{get:block})
  HTMLMediaElement.prototype.play=block
  const connect=AudioNode.prototype.connect, disconnect=AudioNode.prototype.disconnect
  AudioNode.prototype.connect=function(node,...rest) {
    if (node===this.context.destination) {
      this.context.edge=this
      this.context.wired=true
      return connect.call(this,this.context.meter,...rest)
    }
    return connect.call(this,node,...rest)
  }
  AudioNode.prototype.disconnect=function(...args) {
    if (this.context.edge===this) this.context.wired=false
    return disconnect.apply(this,args)
  }
  window.monitors=[]
  window.AudioContext=class extends AudioContext {
    constructor(opts) {
      super({...opts,sinkId:{type:'none'}})
      this.meter=this.createAnalyser()
      this.peak=0
      monitors.push(this)
      const pcm=new Float32Array(this.meter.fftSize)
      const timer=setInterval(()=>{
        if (this.state==='closed') return clearInterval(timer)
        this.meter.getFloatTimeDomainData(pcm)
        for(const v of pcm) this.peak=Math.max(this.peak,Math.abs(v))
      },10)
    }
  }
}

async function test(browser,origin) {
  guard()
  const url=origin?origin+prefix+'r108/':pathToFileURL(dir+'Replay.html').href
  const context=await browser.newContext({offline:!origin,permissions:[],serviceWorkers:'block',
    viewport:{width:1366,height:1040}})
  await context.addInitScript(isolate)
  await context.route('**/*',route=>{
    const loc=route.request().url()
    if (loc===url || (origin && loc.startsWith(origin+prefix))) return route.continue()
    if (origin && loc===origin+'/minimidi') return route.fulfill({body:'Labs index',contentType:'text/html'})
    errors.push(loc)
    return route.abort()
  })
  const p=await context.newPage()
  p.setDefaultTimeout(7500)
  p.on('pageerror',e=>errors.push(String(e)))
  const read=id=>p.textContent('#'+id)
  const click=id=>p.click('#'+id)
  const ready=async()=>{
    await p.waitForSelector('#play:enabled')
    assert.equal(await read('status'),'✓ Native match')
    assert.equal(await p.locator('#results tr.bad').count(),0)
    assert.equal(await p.locator('#results tr').count(),9)
  }
  const choose=async(id,value)=>{
    guard()
    if (await p.inputValue('#'+id)!==value) await p.selectOption('#'+id,value)
    await ready()
  }
  // Keep the page CSP intact. Playwright waitForFunction uses string eval.
  async function until(predicate) {
    for(let i=0;i<100;i++) {
      if(await p.evaluate(predicate)) return
      await p.waitForTimeout(30)
    }
    throw Error('Timed out waiting for '+predicate)
  }
  const silent=()=>until(()=>monitors.every(m=>!m.wired && m.state==='closed'))
  const sound=()=>p.click('button[data-sound]')
  const signal=()=>until(()=>monitors.at(-1)?.peak>0.01)
  if (origin) {
    const home=await context.request.get(origin+prefix)
    assert.equal(home.status(),200)
    assert.match(await (await context.request.get(origin+prefix+'views.js')).text(),/replayLink.*r108\//)
    const redirect=await context.request.get(url.slice(0,-1),{maxRedirects:0})
    assert.equal(redirect.headers().location,'r108/')
    const response=await context.request.get(url)
    assert.match(response.headers()['permissions-policy'],/midi=\(\), usb=\(\), serial=\(\)/)
    assert.ok((await response.body()).equals(readFileSync(dir+'Replay.html')))
  }
  await p.goto(url)
  await ready()
  assert.equal(await p.textContent('[data-sound]'),'Enable sound')
  assert.equal(await p.locator('#lamps i').count(),55)
  assert.equal(await read('panelCRC'),'b8af0fff')
  assert.equal(await read('total'),'204 delivered')
  const download=p.waitForEvent('download')
  await click('kit')
  const kit=await download
  assert.ok(readFileSync(await kit.path()).equals(readFileSync(dir+'R108-board-kit.zip')))
  await click('play')
  await until(()=>Number(document.querySelector('#seek').value)>4800)
  await click('play')
  assert.equal(await p.evaluate(()=>monitors.length),0)
  await click('jump')
  assert.equal(await read('keys'),'4')
  assert.equal(await read('clip'),'Held')
  assert.equal(await read('mask'),'0x000040e0')
  await p.locator('#seek').focus()
  await p.keyboard.press('ArrowRight')
  assert.equal(await p.inputValue('#seek'),'672001')
  await p.click('#bars button:nth-child(5)')
  assert.equal(await p.inputValue('#seek'),'384000')
  await p.click('#bars button:nth-child(7)')
  assert.equal(await p.inputValue('#seek'),'576000')
  assert.equal(await p.locator('#events .current').count(),5)
  await p.click('#events button:last-child')
  assert.equal(await p.inputValue('#seek'),'576000')
  const expected={bank:'90fa9a81',flash:'42bae1a3',synth:'cf8c37b8',panic:'5a061003',
    loss:'7c7f267f',pressure:'1431346c',late:'90fa9a81',answer:'390e3ee1'}
  let runs=0
  for (const width of ['48','64']) {
    await choose('width',width)
    for (const player of ['stock','sessions']) {
      await choose('player',player)
      for (const [scenario,crc] of Object.entries(expected)) {
        await choose('take',scenario)
        assert.equal(await p.textContent('#results tr:last-child td:nth-child(4)'),crc)
        ++runs
        if(scenario==='panic') {
          await click('jump')
          assert.equal(await read('pending'),player==='stock'?'4':'0')
          assert.equal(await read('state'),'Panic')
          assert.equal(await read('keys'),'0')
          assert.equal(await read('total'),player==='stock'?'172 delivered':'169 delivered')
        }
        if(scenario==='loss') {
          await click('jump')
          assert.equal(await read('keys'),'0')
          assert.equal(await read('clip'),'Held')
        }
        if (scenario==='pressure') assert.match(await read('counters'),/16 stale/)
      }
    }
  }
  assert.equal(await p.evaluate(()=>monitors.length),0)
  await choose('take','bank')
  await sound()
  await click('play')
  await signal()
  await sound()
  await silent()
  await click('rewind')
  await sound()
  await p.reload()
  await ready()
  assert.equal(await p.textContent('[data-sound]'),'Mute sound')
  assert.equal(await p.evaluate(()=>monitors.length),0)
  await click('play')
  await signal()
  await sound()
  await silent()
  await click('rewind')
  await p.setViewportSize({width:375,height:830})
  await choose('take','panic')
  await click('jump')
  await p.click('#status')
  assert.ok(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
  assert.ok(await p.locator('details[open]').count())
  await p.screenshot({path:dir+'mobile.png',fullPage:true})
  await p.setViewportSize({width:1366,height:1010})
  await p.locator('summary').click()
  await p.screenshot({path:dir+'panic.png',fullPage:true})
  if (origin) {
    await p.focus('a.brand')
    await p.keyboard.press('Enter')
    await p.waitForURL(origin+'/minimidi')
    await p.goto(url)
    await ready()
    await p.click('.brand svg')
    await p.waitForURL(origin+'/minimidi')
  }
  await context.close()
  assert.deepEqual(errors,[])
  console.log('Muted Chromium',browser.version(),origin?'hosted':'standalone',runs,
    'reference matches, 55 lamps, 384-byte score kit, opt-in and immediate mute, mobile layout')
}

;(async()=>{
  guard()
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input',
    '--disable-background-networking','--disable-component-update','--no-first-run']})
  let runtime
  try {
    if (process.argv.includes('--hosted')) {
      const {serveLabs}=await import('../build/r11/hosted.mjs')
      runtime=await serveLabs({bind:'127.0.0.1',port:0})
      await test(browser,new URL(runtime.url).origin)
    } else if (process.argv.includes('--live')) {
      const ip=Object.values(require('node:os').networkInterfaces()).flat().find(i=>!i.internal&&i.family==='IPv4').address
      await test(browser,'http://'+ip+':8106')
    } else await test(browser)
  } finally {await runtime?.stop(); await browser.close()}
})().catch(err=>{console.error(err,errors);process.exitCode=1})
