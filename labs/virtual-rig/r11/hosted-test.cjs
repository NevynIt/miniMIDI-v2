// An HTTPS proxy strips the Labs prefix, including for the socket upgrade.
// No production cookie, external network requests or audio destination.
const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const http=require('node:http')
const https=require('node:https')
const fs=require('node:fs')
const os=require('node:os')
const path=require('node:path')
const {once}=require('node:events')
const {execFileSync}=require('node:child_process')
const prefix='/minimidi/virtual-rig'
const base=prefix+'/r11/'
const args=['--mute-audio','--disable-audio-output','--disable-audio-input',
            '--disable-background-networking','--disable-component-update','--no-first-run']
const errors=[]
const expect=(p,sel,t)=>p.locator(sel).filter({hasText:t}).waitFor()
const count=(p,n)=>expect(p,'#voices',n+' held')
const peers=(p,n)=>expect(p,'#surfaces',n+' surface')
const level=(p,n)=>expect(p,'#level',new RegExp('^'+n+'$'))
const check=(p,sel)=>p.locator(sel).click()
const audio=p=>p.evaluate(()=>window.sound)

function proxy() {
  const temp=fs.mkdtempSync(path.join(os.tmpdir(),'rig-https-'))
  let server,upstream
  try {
    execFileSync('openssl',['req','-x509','-newkey','rsa:2048','-nodes','-days','1',
      '-subj','/CN=localhost','-keyout','host.key','-out','host.crt'],{cwd:temp,stdio:'ignore'})
    server=https.createServer({key:fs.readFileSync(path.join(temp,'host.key')),
                               cert:fs.readFileSync(path.join(temp,'host.crt'))})
  } finally { fs.rmSync(temp,{recursive:true}) }
  const opts=req=>({host:'127.0.0.1',port:upstream,path:req.url.slice(prefix.length),headers:req.headers})
  server.on('request',(req,res)=>{
    if (!req.url.startsWith(prefix+'/')) return res.writeHead(404).end()
    http.request({...opts(req),method:req.method},back=>{
      res.writeHead(back.statusCode,back.headers)
      back.pipe(res)
    }).on('error',()=>res.writeHead(502).end()).end()
  })
  server.on('upgrade',(req,socket,head)=>{
    if (req.url!==base+'midi') return socket.destroy()
    const forward=http.request(opts(req))
    forward.on('upgrade',(response,back,extra)=>{
      socket.write('HTTP/1.1 101 Switching Protocols\r\n')
      for (const [k,v] of Object.entries(response.headers)) socket.write(k+': '+v+'\r\n')
      socket.write('\r\n')
      if (head.length) back.write(head)
      if (extra.length) socket.write(extra)
      back.on('error',()=>socket.destroy())
      socket.on('error',()=>back.destroy())
      back.pipe(socket).pipe(back)
    })
    forward.on('response',res=>{res.resume();socket.destroy()})
    forward.on('error',()=>socket.destroy())
    forward.end()
  })
  return {server,setTarget:port=>{upstream=port}}
}

async function newPage(browser,origin,skew=0) {
  const p=await browser.newPage({ignoreHTTPSErrors:true,permissions:[],serviceWorkers:'block',
    viewport:{width:1380,height:960}})
  p.setDefaultTimeout(6000)
  p.on('pageerror',err=>errors.push(err.message))
  p.on('console',m=>{if(m.type()==='error')errors.push(m.text())})
  await p.route('**/*',r=>{
    if(new URL(r.request().url()).origin===origin) return r.continue()
    errors.push('Unexpected request')
    return r.abort()
  })
  await p.addInitScript(skew=>{
    if (skew) Object.defineProperty(performance,'timeOrigin',{value:performance.timeOrigin+skew})
    const forbidden=()=>{throw Error('Forbidden device API')}
    for (const prop of ['mediaDevices','requestMIDIAccess','usb','serial','hid','bluetooth'])
      Object.defineProperty(navigator,prop,{get:forbidden})
    Object.defineProperty(navigator,'clipboard',{value:{writeText:s=>{window.copied=s}}})
    window.sound={opened:0,closed:0,attacks:0,t:0}
    // Real Web Audio nodes on a private buffer. The test drives their clock.
    window.AudioContext=class {
      constructor() {
        sound.opened++
        const offline=window.offline=new OfflineAudioContext(1,14400,48000)
        this.destination=offline.destination
        this.state='running'
        this.createGain=()=>offline.createGain()
        this.createOscillator=()=>{ sound.attacks++; return offline.createOscillator() }
      }
      get currentTime(){ return sound.t }
      async resume(){}
      async close(){ this.state='closed'; sound.closed++ }
    }
    window.webkitAudioContext=window.AudioContext
  },skew)
  return p
}
async function exercise(origin,app,browsers) {
  const home=origin+prefix+'/'
  const a=await newPage(browsers[0],origin)
  const b=await newPage(browsers[1],origin,90000)
  const side=await newPage(browsers[1],origin,-55000)
  for(const [path,selector] of [['apc.html','#apc'],['sequencer.html','#captureStatus'],
    ['patchbay.html','#trace'],['mixer.html','.strip'],['synth.html','#library'],['three/','#keys']]) {
    await side.goto(home+path)
    await side.locator(selector).first().waitFor({state:'attached'})
    assert.equal((await audio(side)).opened,0)
  }
  await a.goto(home)
  await a.locator('.roomLink').waitFor()
  await a.screenshot({path:'hosted-rig.png'})
  const location=await a.locator('.roomLink').evaluate(el=>el.href)
  assert.equal(location,origin+base)
  await a.goto(location)
  await peers(a,1)
  await level(a,60)
  await expect(a,'.safe',/ms RTT/)
  assert.match(new URL(a.url()).hash,/^#[a-f0-9]{32}$/)
  assert.equal(await a.locator('.brand').getAttribute('href'),'/minimidi')
  assert.equal(await a.locator('a.division').evaluate(el=>el.href),home)
  await check(a,'#copy')
  const invite=await a.evaluate(()=>window.copied)
  assert.equal(invite,origin+base+'?surface'+new URL(a.url()).hash)
  assert.equal(invite,await a.locator('#open').evaluate(el=>el.href))
  await b.goto(invite)
  await peers(b,2)
  await peers(a,2)
  const extra=[]
  try {
    for(let i=0;i<3;i++) {
      const guest=await newPage(browsers[1],origin)
      extra.push(guest)
      await guest.goto(invite)
      if (i<2) await peers(a,3+i)
      else await expect(guest,'#status','Role already in use')
    }
    await peers(b,4)
    for (const guest of extra) assert.equal((await audio(guest)).opened,0)
  } finally {await Promise.all(extra.map(p=>p.close()))}
  await peers(a,2)
  await side.goto(location)
  await peers(side,1)
  await level(side,60)
  assert.notEqual(new URL(side.url()).hash,new URL(invite).hash)
  if (app) assert.equal(app.rooms.size,2)
  await check(b,'#hold')
  await count(a,3)
  await expect(a,'#lights','3 note')
  await count(side,0)
  for (const p of [a,b,side]) assert.equal((await audio(p)).opened,0)
  await check(b,'#hold')
  await count(a,0)
  await check(b,'#listen')
  await expect(b,'#listen','Mute sound')
  assert.equal((await audio(b)).attacks,0)
  await check(a,'#more')
  await level(b,61)
  await level(side,60)
  await check(a,'#hold')
  await count(a,3)
  await b.waitForFunction(()=>sound.attacks===3)
  assert.equal((await audio(a)).opened,0)
  await a.screenshot({path:'hosted-session.png',fullPage:true})
  await b.screenshot({path:'hosted-surface.png',fullPage:true})
  await b.evaluate(()=>sound.t=.12)
  await check(a,'#hold')
  await count(a,0)
  await expect(b,'#lights','0 note')
  const peak=await b.evaluate(async()=>{
    const samples=(await offline.startRendering()).getChannelData(0)
    return [Math.max(...samples),Math.max(...samples.slice(-2400).map(Math.abs))]
  })
  assert(peak[0]>.01 && peak[0]<.07 && peak[1]===0)
  await check(b,'#listen')
  assert.equal((await audio(b)).closed,1)
  await check(a,'#listen')
  await check(b,'#listen')
  await check(b,'#hold')
  await count(a,3)
  await b.waitForFunction(()=>sound.attacks===6)
  await a.waitForFunction(()=>sound.attacks===3)
  await check(b,'#listen')
  assert.equal((await audio(a)).closed,0)
  await check(b,'#plug')
  await count(a,0)
  await check(b,'#plug')
  await peers(a,2)
  await expect(b,'#listen','Enable sound')
  await check(a,'#panic')
  await expect(b,'#status','Panic held')
  await expect(a,'#listen','Mute sound')
  await expect(side,'#status','connected')
  assert.equal((await audio(a)).closed,1)
  await check(b,'#panic')
  await expect(a,'#status','connected')
  await check(a,'#hold')
  await count(a,3)
  await a.waitForFunction(()=>sound.attacks===6)
  assert.equal((await audio(a)).opened,2)
  assert.equal((await audio(b)).opened,2)
  await check(a,'#hold')
  await count(a,0)
  await a.reload()
  await level(a,61)
  await peers(a,2)
  assert.equal((await audio(a)).opened,0)
  await expect(a,'#listen','Mute sound')
  await check(a,'#hold')
  await a.waitForFunction(()=>sound.attacks===3)
  await check(a,'#connection')
  await expect(a,'#listen','Mute sound')
  assert.equal((await audio(a)).closed,1)
  await check(a,'#connection')
  await peers(a,2)
  for (const width of [320,350,390,768,1024,1380]) {
    await a.setViewportSize({width,height:900})
    assert(await a.evaluate(()=>document.documentElement.scrollWidth===innerWidth),'layout '+width)
    if(width===390) await a.screenshot({path:'hosted-phone.png'})
  }
  await check(a,'a.division')
  await a.waitForURL(home)
  await a.locator('.roomLink').waitFor()
  await expect(b,'#open','Open session')
  assert.equal(await b.locator('#open').evaluate(el=>el.href),location+new URL(invite).hash)
  assert.deepEqual(errors,[])
  console.log('Workbenches, linked invite, separate room, skewed clocks, independent opt-in audio, release, mute, Panic and reconnect passed. Digital peak / tail',peak)
}

async function main() {
  const {serveLabs}=await import('./hosted.mjs')
  const browsers=[]
  const {server,setTarget}=proxy()
  let app
  try {
    if (process.argv.includes('--live')) {
      for(let i=0;i<2;i++) browsers.push(await chromium.launch({args}))
      return await exercise('http://127.0.0.1:8106',null,browsers)
    }
    server.listen(0,'127.0.0.1')
    await once(server,'listening')
    const origin='https://127.0.0.1:'+server.address().port
    app=await serveLabs({bind:'127.0.0.1',port:0,origin})
    setTarget(new URL(app.url).port)
    for (const p of ['/hosted.mjs','/r11/server.mjs','/r11/room.mjs','/r11/midi','/r11/fixtures/gestures.json'])
      assert.equal((await fetch(new URL(p,app.url))).status,404)
    assert.equal((await fetch(new URL('/lib/audio.wasm',app.url))).headers.get('content-type'),'application/wasm')
    for(let i=0;i<2;i++) browsers.push(await chromium.launch({args}))
    await exercise(origin,app,browsers)
  } finally {
    await Promise.all(browsers.map(b=>b.close()))
    server.close()
    server.closeAllConnections()
    await app?.stop()
    if(errors.length) console.log(errors)
  }
}
main().catch(e=>{console.error(e);process.exitCode=1})
