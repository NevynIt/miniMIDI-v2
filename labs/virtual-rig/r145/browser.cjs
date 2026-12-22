const assert = require('node:assert/strict')
const {chromium} = require('playwright')
const {existsSync, readFileSync} = require('node:fs')
const {pathToFileURL} = require('node:url')
const dir = 'build/r145/', prefix = '/minimidi/virtual-rig/'
const errors = []
function guard() {
  assert.ok(!existsSync('/tmp/minimidi-watch-20261219/STOP'),'STOP requested')
}

// No real device APIs. Intercept every destination edge in a meter with no
// outgoing connection. A silent sink and browser flags are additional guards.
function isolate() {
  const block = ()=>{ throw Error('Forbidden output or device request') }
  for(const name of ['usb','serial','hid','mediaDevices','bluetooth'])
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

// Device lifetime is outside the tab. Use two OUT ports, no input,
// reordered enumeration and one unrelated output. No OS MIDI requests.
function fakePorts() {
  window.midiRequests=0
  window.permit=false
  class Output extends EventTarget {
    constructor(name,id,cable) {
      super()
      Object.assign(this,{name,id,cable,state:'connected',type:'output'})
    }
    async open(){this.opened=true}
    send(bytes,...other) {
      if(!this.opened || this.state!=='connected' || other.length)throw Error('invalid send')
      console.debug('R145 '+JSON.stringify([this.cable,...bytes]))
    }
    async close(){this.opened=false}
  }
  window.ports=new Map([['p',new Output('APC Live R110 MIDI 2','p',1)],
    ['x',new Output('Other device','x',2)],['k',new Output('APC Live R110 MIDI 1','k',0)]])
  Object.defineProperty(navigator,'requestMIDIAccess',{value:async opts=>{
    window.midiRequests++
    if(!window.permit || opts.sysex!==false)throw Error('Permission denied')
    return {outputs:ports,inputs:new Map()}
  }})
}
async function until(test,label) {
  for(let i=0;i<180;i++) {
    guard()
    if(await test())return
    await new Promise(resolve=>setTimeout(resolve,30))
  }
  throw Error('Timed out waiting for '+label)
}
const urlFile=pathToFileURL(dir+'Join.html').href
const status=(p,part)=>until(async()=> (await p.textContent('#notice')).includes(part),part)
const expect=(p,id,value)=>until(async()=>await p.textContent('#'+id)===value,id+' '+value)
const ready=page=>page.waitForSelector('#phrase:enabled')
async function session(browser,origin) {
  const url=origin?origin+prefix+'r145/':urlFile
  const context=await browser.newContext({offline:!origin,permissions:[],serviceWorkers:'block',
    viewport:{width:1280,height:1024}})
  await context.addInitScript(isolate)
  await context.addInitScript(fakePorts)
  await context.route('**/*',r=>{
    const loc=r.request().url()
    if(loc===url || (origin && loc.startsWith(origin+prefix)))return r.continue()
    if(origin && loc===origin+'/minimidi')return r.fulfill({body:'Labs index',contentType:'text/html'})
    errors.push(loc)
    return r.abort()
  })
  context.setDefaultTimeout(6000)
  context.on('page',p=>p.on('pageerror',e=>errors.push(String(e))))
  return {context,url}
}

async function rehearsal(browser,origin) {
  const {context,url}=await session(browser,origin)
  const p=await context.newPage()
  const click=id=>p.click('#'+id)
  const read=id=>p.textContent('#'+id)
  const silent=()=>until(()=>p.evaluate(()=>monitors.every(m=>!m.wired && m.state==='closed')),'mute')
  await p.goto(url)
  await ready(p)
  assert.equal(await p.textContent('[data-sound]'),'Enable sound')
  assert.equal(await p.evaluate(()=>monitors.length+midiRequests),0)
  if(origin) {
    const response=await context.request.get(url)
    assert.match(response.headers()['permissions-policy'],/midi=\(\)/)
    assert.ok((await response.body()).equals(readFileSync(dir+'Join.html')))
    assert.equal(await p.locator('#ports').isVisible(),false)
    const download=p.waitForEvent('download')
    await click('save')
    assert.ok(readFileSync(await (await download).path()).equals(readFileSync(dir+'Join.html')))
  }
  await p.click('[data-sound]')
  await click('phrase')
  await until(()=>p.evaluate(()=>monitors.at(-1)?.peak>.001),'local signal')
  await expect(p,'count','24 retained')
  await expect(p,'hits','0')
  await click('sim')
  await silent()
  await click('local')
  await p.keyboard.down('d')
  await until(()=>p.evaluate(()=>monitors.length===2 && monitors.at(-1)?.peak>.001),'keyboard after handoff')
  await p.keyboard.up('d')
  await expect(p,'count','26 retained')
  await p.click('[data-sound]')
  await silent()
  await click('sim')
  await click('phrase')
  await expect(p,'count','50 retained')
  await expect(p,'hits','4')
  await click('local')
  await click('band')
  await until(async()=>Number(await read('clips'))>0,'band')
  const route=await read('route')
  await click('sim')
  await click('chord')
  await expect(p,'held','3')
  await expect(p,'sustain','Down')
  await click('local')
  await expect(p,'held','0')
  await expect(p,'sustain','Up')
  await click('sim')
  await click('draft')
  await click('other')
  await click('apply')
  await status(p,'stale turn')
  await expect(p,'master','86')
  await click('down')
  await expect(p,'master','83')
  await click('draft')
  await click('apply')
  await expect(p,'master','86')
  await click('down')
  await expect(p,'master','83')
  await p.keyboard.down('a')
  await p.keyboard.down('a')
  await expect(p,'held','1')
  await p.keyboard.up('a')
  await expect(p,'held','0')
  await click('chord')
  await expect(p,'held','3')
  await click('leave')
  await expect(p,'held','0')
  const clips=Number(await read('clips'))
  await until(async()=>Number(await read('clips'))>clips,'uninterrupted backing')
  await click('sim')
  await expect(p,'hits','11')
  assert.match(await read('run'),/^Run 1 /)
  assert.equal(await read('route'),route)
  assert.equal(await read('conflicts'),'0')
  await click('phrase')
  await p.waitForTimeout(300)
  await click('leave')
  const cancelled=await read('count')
  await p.waitForTimeout(510)
  assert.equal(await read('count'),cancelled)
  await click('sim')
  await click('restore')
  await ready(p)
  await click('chord')
  await expect(p,'held','3')
  await p.screenshot({path:dir+'rehearsal.png',fullPage:true})
  await click('release')
  await expect(p,'held','0')
  assert.equal(await p.evaluate(()=>midiRequests),0)
  await p.setViewportSize({width:375,height:800})
  assert.ok(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
  await p.screenshot({path:dir+'mobile.png',fullPage:true})
  if(origin) {
    await p.focus('.brand')
    await p.keyboard.press('Enter')
    await p.waitForURL(origin+'/minimidi')
    await p.goto(url)
    await ready(p)
    await p.click('.brand svg')
    await p.waitForURL(origin+'/minimidi')
  }
  await context.close()
  console.log(origin?'Hosted':'File','two destinations, 24 + 24 packets, 3 pedal gates released, same run and route, K8 stale turn blocked, no device requests')
}

// Chromium exercises the actual standalone operator UI. Its fake outputs
// synchronously log immediate MIDI bytes. The external WASM player persists
// through the tab's destruction, with no reset or synthetic note clean-up.
async function closeTest(browser) {
  const {context,url}=await session(browser)
  const {Device,score}=await import('./player.mjs')
  const {allowed}=await import('./client.mjs')
  const alpha=new Device(await require('../build/r145/travel.js')())
  const packets=[]
  const ticker=setInterval(()=>alpha.advance(10),10)
  const state=()=>alpha.state()
  async function tab() {
    const p=await context.newPage()
    p.on('console',message=>{
      if(!message.text().startsWith('R145 '))return
      const packet=JSON.parse(message.text().slice(5)),[port,...data]=packet
      if(!allowed(port,data) || !alpha.write(port,data)) errors.push('Refused '+packet)
      packets.push(packet)
    })
    await p.goto(url)
    await ready(p)
    assert.equal(await p.evaluate(()=>midiRequests),0)
    await p.click('#access')
    await status(p,'permission denied')
    await p.evaluate(()=>{window.permit=true})
    await p.click('#access')
    assert.equal(await p.locator('#keyPort option').count(),3)
    await p.selectOption('#keyPort','k')
    await p.selectOption('#panelPort','k')
    await p.check('#confirmed')
    await p.click('#connect')
    await status(p,'distinct')
    await p.selectOption('#keyPort','p')
    await p.check('#confirmed')
    await p.click('#connect')
    await status(p,'reversed')
    await p.selectOption('#keyPort','k')
    await p.selectOption('#panelPort','p')
    await p.check('#confirmed')
    await p.click('#connect')
    await expect(p,'destination','Native · send only')
    assert.ok(await p.locator('#monitor').isHidden())
    await expect(p,'sentKeys','0')
    await expect(p,'sentPanel','0')
    assert.equal(await p.evaluate(()=>monitors.length),0)
    return p
  }
  try {
    let p=await tab()
    assert.equal(packets.length,0)
    await p.click('#phrase')
    await until(()=>packets.length>=24,'kit + Reed')
    assert.deepEqual(packets,score().map(([,port,b])=>[port,...b]))
    await until(()=>state().attacks===4 && !state().held,'four fresh notes')
    await expect(p,'sentKeys','8')
    await expect(p,'sentPanel','16')
    assert.ok(state().nz>0)
    assert.equal(state().page,0)
    await p.click('#up')
    await until(()=>state().published===86,'K8 +1')
    await p.click('#down')
    await until(()=>state().published===83,'K8 -1')
    await p.click('#local')
    alpha.toggleBand()
    await until(()=>state().playing && state().clips>0,'normal Play')
    const warm=state()
    await p.check('#confirmed')
    await p.click('#connect')
    await expect(p,'destination','Native · send only')
    await p.click('#chord')
    await until(()=>state().held===3 && state().pedal===1 && !state().down,'sustained Dm')
    const before=state()
    await p.close({runBeforeUnload:true})
    await until(()=>p.isClosed(),'tab closed')
    await until(()=>!state().pedal && !state().held,'page exit pedal-up')
    const count=packets.length
    assert.equal(count,34) // 24 phrase + 2 turns + 7 chord + pedal up
    assert.deepEqual(packets.at(-1),[0,176,64,0])
    await until(()=>state().clips>before.clips,'band continues after close')
    p=await tab()
    const after=state()
    assert.equal(packets.length,count)
    for(const k of ['run','session','attacks','route']) assert.equal(after[k],before[k],k)
    assert.ok(after.position>before.position && before.position>warm.position)
    assert.equal(after.conflicts+after.drops,0)
    assert.equal(await p.textContent('#level'),'No readback')
    await p.keyboard.down('s')
    await p.keyboard.down('s')
    await until(()=>state().held===1,'new F4')
    await p.keyboard.up('s')
    await until(()=>!state().held,'fresh release')
    assert.equal(state().attacks,after.attacks+1)
    await p.evaluate(()=>{
      const panel=ports.get('p')
      panel.state='disconnected'
      panel.dispatchEvent(new Event('statechange'))
    })
    await expect(p,'destination','Detached')
    await status(p,'output lost')
    console.log('Fake Web MIDI with external rev 6 player',JSON.stringify({session:after.session,
      run:after.run,heldBefore:before.held,heldAfter:after.held,packetCount:count,returnAttacks:1,
      clockAdvanced:after.position>before.position,routeUnchanged:true,permissionDenial:true,portLoss:true}))
  } finally {clearInterval(ticker);await context.close()}
}

;(async()=>{
  guard()
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input',
    '--disable-background-networking','--disable-component-update','--no-first-run']})
  let runtime
  try {
    console.log('Muted Chromium',browser.version())
    if(process.argv.includes('--hosted')){
      const {serveLabs}=await import('../build/r11/hosted.mjs')
      runtime=await serveLabs({bind:'127.0.0.1',port:0})
      await rehearsal(browser,new URL(runtime.url).origin)
    } else if (process.argv.includes('--live')) {
      const ip=Object.values(require('node:os').networkInterfaces()).flat().find(i=>!i.internal&&i.family==='IPv4').address
      await rehearsal(browser,'http://'+ip+':8106')
    } else {
      await closeTest(browser)
      await rehearsal(browser)
    }
    assert.deepEqual(errors,[])
  } finally {await runtime?.stop();await browser.close()}
})().catch(err=>{console.error(err,errors);process.exitCode=1})
