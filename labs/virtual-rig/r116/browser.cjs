const assert=require('node:assert/strict')
const {chromium}=require('playwright')
const {readFileSync,existsSync}=require('node:fs')
const {pathToFileURL}=require('node:url')
const dir='build/r116/',file=dir+'STAGE.HTM',prefix='/minimidi/virtual-rig/'
const errors=[]
const guard=()=>assert(!existsSync('/tmp/minimidi-watch-20261219/STOP'),'STOP requested')

// Each source ends in a digital analyser, a zero gain, and a silent sink.
// Browser flags disable host I/O too. All permissions refer to fakes only.
function isolate() {
  const block=()=>{throw Error('Forbidden device API')}
  for(const key of ['usb','hid','mediaDevices','bluetooth'])
    Object.defineProperty(navigator,key,{get:block})
  HTMLMediaElement.prototype.play=block
  const connect=AudioNode.prototype.connect, disconnect=AudioNode.prototype.disconnect
  AudioNode.prototype.connect=function(destination,...args){
    const c=this.context
    if (c.probe && destination===c.destination) {
      c.edge=this
      c.wired=true
      return connect.call(this,c.probe,...args)
    }
    return connect.call(this,destination,...args)
  }
  AudioNode.prototype.disconnect=function(...args){
    if (this===this.context.edge) this.context.wired=false
    return disconnect.apply(this,args)
  }
  window.monitors=[]
  window.AudioContext=class extends AudioContext {
    constructor(opts) {
      if (monitors.some(c=>c.wired)) throw Error('Two simultaneous monitors')
      super({...opts,sinkId:{type:'none'}})
      const meter=this.createAnalyser(), zero=this.createGain()
      zero.gain.value=0
      meter.connect(zero).connect(this.destination)
      this.probe=meter
      this.peak=0
      monitors.push(this)
      const row=new Float32Array(meter.fftSize)
      const timer=setInterval(()=>{
        if (this.state==='closed') return clearInterval(timer)
        meter.getFloatTimeDomainData(row)
        for(const x of row) this.peak=Math.max(this.peak,Math.abs(x))
      },10)
    }
  }
  window.allowed=false
  window.requests=0
  window.packets=[]
  class Port extends EventTarget {
    constructor(id,type='output'){
      super()
      Object.assign(this,{id,name:'miniMIDI APC '+id,type,state:'connected'})
    }
    async open(){this.opened=true}
    send(b){
      if (!this.opened) throw Error('closed port')
      packets.push([this.id,...b])
      if (this.id==='1' && b[0]===176 && b[1]===119 && window.replyLights) {
        const frame=[b,...window.replyLights]
        setTimeout(()=>window.returnLamps(frame),24)
      }
    }
    async close(){this.opened=false}
  }
  const lamp=new Port('lights','input')
  window.returnLamps=bytes=>bytes.forEach(data=>lamp.dispatchEvent(Object.assign(new Event('midimessage'),{data})))
  Object.defineProperty(navigator,'requestMIDIAccess',{value:async opts=>{
    requests++
    if (!allowed || opts.sysex!==false) throw Error('Access refused')
    return {outputs:new Map([['1',new Port('1')],['2',new Port('2')]]),inputs:new Map([['lights',lamp]])}
  }})
  Object.defineProperty(navigator,'serial',{value:{
    async requestPort() {
      requests++
      if (!allowed) throw Error('Access refused')
      let stream
      return {
        async open(){},async close(){},async setSignals(){},
        readable:new ReadableStream({start(s){stream=s}}),
        writable:new WritableStream({async write(chunk){
          const line=new TextDecoder().decode(chunk)
          const reply=await window.fixtureLine(line)
          stream.enqueue(new TextEncoder().encode(reply))
        }})
      }
    }
  }})
}
async function test(browser,origin) {
  guard()
  const name=origin?'hosted':'file'
  const url=origin?origin+prefix+'r116/':pathToFileURL(file).href
  const context=await browser.newContext({offline:!origin,permissions:[],serviceWorkers:'block',
    viewport:{width:1440,height:1000}})
  await context.addInitScript(isolate)
  const {Fixture}=await import('./transport.mjs')
  const target=new Fixture(await require('../build/r116/player.js')())
  const session=target.attach()
  const lines=[]
  await context.exposeFunction('fixtureLine',async line=>{
    assert(/^M1[HIGTRF][A-F0-9]+\n$/.test(line))
    lines.push(line[2])
    return session.exchange(line)
  })
  await context.route('**/*',r=>{
    const loc=r.request().url()
    if (loc===url || (origin && loc.startsWith(origin+prefix))) return r.continue()
    if (origin && loc===origin+'/minimidi') return r.fulfill({contentType:'text/html',body:'Labs index'})
    errors.push('Unexpected request '+loc)
    return r.abort()
  })
  const p=await context.newPage()
  p.setDefaultTimeout(4500)
  p.on('pageerror',e=>errors.push(e.stack?.slice(0,320)))
  p.on('console',e=>{if(e.type()==='error')errors.push(e.text().slice(0,200))})
  const click=selector=>p.locator(selector).click()
  const text=selector=>p.locator(selector).innerText()
  async function until(fn,args) {
    const end=Date.now()+4500
    while(Date.now()<end) {
      guard()
      if (await p.evaluate(fn,args)) return
      await p.waitForTimeout(30)
    }
    const state=await p.evaluate(()=>[document.body.innerText.slice(0,800),monitors.map(c=>[c.state,c.wired,c.peak])])
    throw Error(JSON.stringify({args,state}))
  }
  const expect=(sel,part)=>until(([q,v])=>document.querySelector(q).textContent.includes(v),[sel,part])
  const field=key=>'[data-field="'+key+'"]'
  const value=(key,n)=>until(([key,n])=>document.querySelector('[data-field="'+key+'"]').nextElementSibling.textContent===String(n),[key,n])
  const noAudio=()=>until(()=>monitors.every(c=>!c.wired && c.state==='closed' && c.edge.gain.value===0))
  const signal=()=>until(()=>monitors.at(-1)?.wired && monitors.at(-1).peak>.0001)
  const active=()=>p.evaluate(()=>monitors.filter(c=>c.wired).length)
  const change=async(key,n)=>{
    const slider=p.locator(field(key))
    await slider.fill(String(n))
    await value(key,n)
  }
  if (origin) {
    await p.goto(origin+prefix)
    await p.waitForSelector('a[href="r116/"]')
    const old=await fetch(origin+prefix+'r89/')
    assert.match(old.headers.get('permissions-policy'),/serial=\(\)/)
    assert.equal((await fetch(origin+prefix+'r116/player.js')).status,404)
    const page=await fetch(origin+prefix+'r116')
    assert.equal(page.url,url)
    assert.match(page.headers.get('permissions-policy'),/microphone=\(\).*midi=\(self\).*serial=\(self\)/)
    assert.deepEqual(Buffer.from(await page.arrayBuffer()),readFileSync(file))
  }
  const started=Date.now()
  await p.goto(url)
  await expect('#revision','Applied r1')
  const ready=Date.now()-started
  assert.equal(await p.locator('#strips button').count(),8)
  await expect('#lamps','55/55')
  assert.equal(await p.evaluate(()=>requests+monitors.length),0)
  assert.equal(await text('#listen'),'Enable sound')
  for (const width of [320,390,768,900,1024,1152,1280,1440]) {
    await p.setViewportSize({width,height:960})
    assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'layout '+width)
  }
  await p.screenshot({path:dir+name+'-local.png',fullPage:true})
  await click('#kit')
  await expect('#page','Kit')
  await click('.pad[data-note="16"]')
  await click('#voice')
  await expect('#page','Voice')
  assert.equal(await active(),0)
  await p.press('#listen','Enter')
  await expect('#listen','Mute sound')
  await p.locator('apc-key-25').focus()
  await p.keyboard.down('w')
  await signal()
  const localPeak=await p.evaluate(()=>monitors.at(-1).peak)
  await p.keyboard.up('w')
  await click('.knob[data-cc="48"]')
  await value('tone',77)
  await click('#show')
  await expect('#transport','8 bars')
  await click('#panic')
  await expect('#transport','Panic')
  await noAudio()
  await click('.record')
  await expect('#transport','Panic')
  await click('#groove')
  await expect('#transport','Playing')
  await signal()
  guard()
  await click('[data-mode=follow]')
  await noAudio()
  await expect('#badge','Simulated Alpha')
  await value('tone',74)
  await click('#groove')
  await signal()
  const simPeak=await p.evaluate(()=>monitors.at(-1).peak)
  await click('#hold')
  await p.waitForTimeout(140)
  await expect('#hand','pedal down')
  await click('[data-mode=edit]')
  assert(await p.locator('apc-key-25').evaluate(el=>el.inert))
  await click('[data-strip="5"]')
  await change('pan',117)
  await expect('#focus','Reed')
  await expect('#instrument','Bell')
  await click('[data-strip="2"]')
  await click('#race')
  await expect('#notice','Stale edit rejected')
  await value('tone',77)
  await change('tone',92)
  await expect('#notice','confirmed')
  await expect('#hand','pedal down')
  await click('[data-room="0"]')
  await expect('#notice','Echo change applied')
  await expect('#room','g2')
  await p.screenshot({path:dir+name+'-edit.png',fullPage:true})
  const lastSession=await text('#time')
  await click('#drop')
  await noAudio()
  await expect('#lamps','0/55')
  assert.equal(await p.locator('apc-key-25 [data-led]').count(),0)
  await click('#drop')
  await expect('#lamps','55/55')
  await value('tone',92)
  await expect('#hand','pedal down')
  await expect('#transport','Playing')
  assert.notEqual((await text('#time')).split(' · ')[1],lastSession.split(' · ')[1])
  await click('#hold')
  await expect('#hand','pedal up')
  await p.setViewportSize({width:390,height:844})
  await p.screenshot({path:dir+name+'-phone.png',fullPage:true})
  await p.setViewportSize({width:1360,height:900})
  await click('[data-mode=local]')
  await value('tone',77)
  await noAudio()
  await click('#listen')
  await expect('#listen','Enable sound')
  await p.reload()
  await expect('#revision','Applied r1')
  assert.equal(await p.evaluate(()=>requests+monitors.length),0)
  await click('#listen')
  await p.reload()
  await expect('#listen','Mute sound')
  assert.equal(await p.evaluate(()=>monitors.length),0)
  await click('#groove')
  await signal()
  await click('#listen')
  await noAudio()
  guard()
  // Exercise the real connect dialog via injected APIs. Never enumerate
  // devices or transmit host MIDI. Use a third, independent player on CDC.
  await click('#connection')
  await click('#find')
  await expect('#deviceMessage','permission declined')
  await click('#serial')
  await expect('#deviceMessage','Controls unavailable')
  await p.evaluate(()=>{window.allowed=true})
  await click('#find')
  for (const [id,value] of [['panel','1'],['keys','2'],['returns','lights']])
    await p.selectOption('#'+id,value)
  await click('#connect')
  await expect('#deviceMessage','MIDI connected')
  await click('#done')
  await expect('#badge','USB Alpha')
  await expect('#lamps','No lamps returned')
  await click('.key[data-index="14"]')
  assert.deepEqual(await p.evaluate(()=>packets),[])
  await click('#listen')
  await click('.key[data-index="14"]')
  assert.deepEqual(await p.evaluate(()=>packets),[['2',144,62,96],['2',128,62,0]])
  await expect('#lamps','No lamps returned')
  await p.evaluate(b=>returnLamps(b),session.lamps())
  await expect('#lamps','55/55')
  await click('#connection')
  await click('#serial')
  await expect('#deviceMessage','Musical link verified')
  await click('#done')
  await value('tone',74)
  await change('tone',99)
  assert.equal(lines.filter(l=>l==='T').length,1)
  assert.equal(await active(),0)
  await click('[data-mode=follow]')
  await p.locator('.sustain').focus()
  await p.keyboard.down('Space')
  await p.keyboard.down('w')
  await p.evaluate(()=>window.addEventListener('pagehide',()=>{
    sessionStorage.setItem('test-release',JSON.stringify(packets.slice(2)))
  },{once:true}))
  await p.reload()
  await expect('#revision','Applied r1')
  const ending=await p.evaluate(()=>JSON.parse(sessionStorage.getItem('test-release')))
  assert.equal(ending.length,4)
  assert.deepEqual(ending.slice(0,2),[['2',176,64,127],['2',144,62,96]])
  assert(ending.slice(2).some(x=>x[1]===176 && x[2]===64 && x[3]===0))
  assert(ending.slice(2).some(x=>x[1]===128 && x[2]===62))
  assert(!ending.some(x=>x[0]==='1' || x[2]===123))
  assert.equal(await active(),0)
  // Opt into the extra lamp query only with the simulated M1-L endpoint.
  await p.evaluate(frame=>{window.allowed=true;window.replyLights=frame},session.lamps())
  await click('#connection')
  await click('#find')
  for (const [id,v] of [['panel','1'],['keys','2'],['returns','lights']])
    await p.selectOption('#'+id,v)
  await p.check('#pull')
  await click('#connect')
  await click('#done')
  await expect('#lamps','55/55')
  assert.equal(await p.locator('.pad[data-led]').count(),40)
  await p.evaluate(()=>{window.replyLights=null})
  await expect('#lamps','No lamps returned')
  assert.equal(await p.locator('.pad[data-led]').count(),0)
  assert(await p.evaluate(()=>packets.length>1 && packets.every(([i,s,n,v])=>i==='1'&&s===176&&n===119&&v>0)))
  await p.evaluate(frame=>{window.replyLights=frame},session.lamps())
  await expect('#lamps','55/55')
  await click('[data-mode=local]')
  await expect('#lamps','55/55 local')
  assert.equal(await p.evaluate(()=>monitors.length),0)
  if (origin) {
    await p.goto(url)
    const finished=p.waitForEvent('download')
    await click('#save')
    assert.deepEqual(readFileSync(await (await finished).path()),readFileSync(file))
    for (const input of ['mouse','keyboard']) {
      if (input==='mouse') await click('.brand svg')
      else await p.press('.brand','Enter')
      await p.waitForURL(origin+'/minimidi')
      await p.goto(url)
    }
  }
  guard()
  if (origin) {
    const other=await context.newPage()
    await other.goto(url)
    await other.waitForSelector('#listen:enabled')
    await expect('#listen','Mute sound')
    await click('#groove')
    await signal()
    await other.click('#listen')
    await expect('#listen','Enable sound')
    await noAudio()
    await click('#listen')
    await other.waitForSelector('#listen[aria-pressed=true]')
    assert.equal(await other.evaluate(()=>monitors.filter(c=>c.wired).length),0)
    await other.close()
  }
  await p.addInitScript(()=>Object.defineProperty(window,'localStorage',{get(){throw Error('disabled')}}))
  await p.goto(url)
  await expect('#revision','Applied r1')
  await expect('#listen','Enable sound')
  await click('#listen')
  await click('#groove')
  await signal()
  await click('#listen')
  await noAudio()
  await context.close()
  session.close()
  assert.deepEqual(errors,[])
  console.log(name,JSON.stringify({ready,localPeak,simPeak,release:ending,lamps:55,serial:lines.join('')}))
}

;(async()=>{
  guard()
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input',
    '--disable-background-networking','--disable-component-update','--no-first-run']})
  let runtime
  try {
    console.log('Chromium',browser.version())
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
