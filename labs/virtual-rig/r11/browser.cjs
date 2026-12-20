const assert = require('node:assert/strict')
const fs = require('node:fs')
const {chromium} = require('playwright')
const {setTimeout: wait} = require('node:timers/promises')
const result={errors:[]}
const args=['--mute-audio','--disable-audio-output','--disable-audio-input',
            '--disable-background-networking','--disable-component-update','--no-first-run']
const stop=()=>assert(!fs.existsSync('/tmp/minimidi-watch-20261219/STOP'),'STOP requested')
const text=(p,sel)=>p.locator(sel).innerText()
const click=(p,sel)=>p.locator(sel).click()
const expect=(p,sel,value)=>p.locator(sel).filter({hasText:value}).first().waitFor()
const idle=p=>expect(p,'#voices','0 held')
const count=(p,n)=>expect(p,'#voices',n+' held')
const peerCount=(p,n)=>expect(p,'#surfaces',n+' surface')
const generation=async p=>+(await text(p,'#status')).match(/#(\d+)/)[1]
const setLevel=(p,n)=>p.locator('#slider').evaluate((el,n)=>{
  el.value=n
  el.dispatchEvent(new Event('input',{bubbles:true}))
},n)
const level=(p,n)=>expect(p,'#level',new RegExp('^'+n+'$'))
async function tap(p,sel) {
  const button=p.locator(sel)
  await button.scrollIntoViewIfNeeded()
  const box=await button.boundingBox()
  await p.mouse.click(box.x+box.width/2,box.y+box.height/2,{delay:55})
}
async function page(browser,url) {
  const p=await browser.newPage({viewport:{width:1380,height:1000},permissions:[],serviceWorkers:'block'})
  p.setDefaultTimeout(5000)
  p.on('pageerror',e=>result.errors.push(e.message))
  p.on('console',m=>{ if(m.type()==='error') result.errors.push(m.text()) })
  await p.route('**/*',route=>{
    const dst=route.request().url()
    if (new URL(dst).origin===new URL(url).origin || dst.startsWith('blob:')) return route.continue()
    result.errors.push(dst)
    return route.abort()
  })
  await p.addInitScript(()=>{
    function forbidden(){ throw Error('Forbidden device or playback API') }
    for (const prop of ['Audio','AudioContext','webkitAudioContext','RTCPeerConnection'])
      Object.defineProperty(window,prop,{value:forbidden})
    for (const prop of ['mediaDevices','requestMIDIAccess','usb','serial','hid','bluetooth'])
      Object.defineProperty(navigator,prop,{get:forbidden})
    window.sockets=[]
    window.WebSocket=class extends WebSocket {
      constructor(...args){ super(...args); window.sockets.push(this) }
    }
  })
  await p.goto(url)
  return p
}
async function download(p) {
  const saved=p.waitForEvent('download')
  await click(p,'#save')
  return JSON.parse(fs.readFileSync(await (await saved).path()))
}
async function handshake(host) {
  const url=host.url.replace(/^http/,'ws')+'midi'
  const {createRequire}=require('node:module')
  let WS
  try { WS=require('ws') }
  catch {
    const pw=createRequire(require.resolve('playwright'))
    WS=createRequire(pw.resolve('playwright-core'))('./lib/utilsBundle.js').ws
  }
  const origin=new URL(host.url).origin
  for (const [path,from,proto] of [[url,origin+'-other','minimidi.r11'],[url+'/other',origin,'minimidi.r11'],[url,origin,'other']]) {
    const status=await new Promise((resolve,reject)=>{
      const s=new WS(path,proto,{origin:from})
      s.on('unexpected-response',(_,r)=>{r.resume(); resolve(r.statusCode)})
      s.on('open',()=>{s.close();reject(Error('Wrong admission'))})
      s.on('error',reject)
    })
    assert.equal(status,403)
  }
  for(const name of ['room.mjs','fixtures/score.hpp','probe','midi']) {
    assert.equal((await fetch(host.url+name)).status,404)
  }
  console.log('Exact origin, subprotocol, socket path and asset list passed')
}
async function controls(host,a,b) {
  stop()
  const room=host.room
  await peerCount(a,2)
  await peerCount(b,2)
  const both=n=>Promise.all([level(a,n),level(b,n)])
  const idA=await generation(a), idB=await generation(b)
  assert.notEqual(idA,idB)
  assert.equal(await b.locator('#session').isVisible(),false)
  await both(60)
  await click(b,'#mirror')
  await click(a,'#loop')
  await count(a,3)
  await setLevel(b,126)
  await both(100)
  assert.equal(await b.inputValue('#slider'),'100')
  await Promise.all([a.screenshot({path:'session-playing.png',fullPage:true}),
                     b.screenshot({path:'surface-playing.png',fullPage:true})])
  await a.locator('.knob[data-cc="48"]').press('ArrowLeft')
  await both(99)
  await tap(b,'.pad[data-note="36"]')
  await both(60)
  const changes=room.trace.filter(m=>m.kind==='applied')
  assert.deepEqual(changes.map(m=>[m.editor,m.bytes[2]]),[[idB,100],[idA,99],[idB,60]])
  assert.match(await text(a,'#loop'),/Running/)
  assert.match(await text(b,'#writer'),new RegExp('Revision 3 · Surface #'+idB))
  const reflections=parseInt(await text(b,'#blocked'))
  assert(reflections>=27)
  assert.equal(await a.locator('#meter .on').count(),5)
  assert.equal(await b.locator('.pad[data-led]').count()>=5,true)
  await click(a,'#panic')
  await idle(a)
  await expect(b,'#status','Panic held')
  await click(b,'#panic')
  await expect(a,'#status','connected')
  await click(a,'#hold')
  await click(b,'#hold')
  await count(a,6)
  await expect(b,'#lights','3 note')
  await a.screenshot({path:'session.png',fullPage:true})
  await b.screenshot({path:'remote.png',fullPage:true})
  await click(b,'#plug')
  await count(a,3)
  await peerCount(a,1)
  await expect(a,'#lights','3 note')
  await setLevel(a,84)
  await level(a,84)
  await click(b,'#plug')
  await peerCount(a,2)
  await both(84)
  assert.equal(await text(b,'#lights'),'0 note lights')
  const afterPlug=await generation(b)
  assert(afterPlug>idB)
  await click(a,'#hold')
  await idle(a)
  await expect(a,'#lights','0 note')
  await click(b,'#hold')
  await count(a,3)
  await b.evaluate(()=>sockets.at(-1).close())
  await idle(a)
  await peerCount(a,2)
  await expect(b,'#status','connected')
  const next=await generation(b)
  assert(next>afterPlug)
  await both(84)
  assert.equal(await text(b,'#lights'),'0 note lights')
  assert.equal(await text(a,'#peak'),'Peak 0.0000')
  await b.locator('#apc').focus()
  await b.keyboard.down('q')
  await count(a,1)
  await expect(a,'#peak',/Peak 0\.0[1-9]/)
  await expect(b,'#lights','1 note')
  await b.keyboard.up('q')
  await idle(a)
  await expect(b,'#lights','0 note')
  result.lifecycle={idA,idB,afterPlug,afterSocket:next,levels:changes.map(m=>m.bytes[2]),
    editors:changes.map(m=>m.editor),reflections,heldBefore:6,heldAfter:3,afterRejoin:0}
  console.log('Applied levels, reflected output, independent ownership, unplug, reconnect and Q passed')
  await click(a,'[data-cable="play>capture"]')
  await expect(b,'[data-cable="play>capture"]','Guarded')
  const mark=room.row
  await tap(b,'.pad[data-note="0"]')
  await expect(b,'#loops','2 blocked')
  await idle(a)
  await wait(300)
  const branch=room.trace.filter(m=>m.row>mark)
  result.loopBlocks=branch.filter(e=>e.kind==='loop blocked').length
  assert.equal(result.loopBlocks,2)
  assert.equal(branch.filter(e=>e.kind==='received' && e.to==='voices').length,2)
  assert.equal(room.pending.length,0)
  await click(b,'[data-cable="play>capture"]')
  await expect(a,'[data-cable="play>capture"]','Off')
  await b.selectOption('#delay','80')
  await a.locator('#delay option:checked').filter({hasText:'80 ms'}).waitFor({state:'attached'})
  const prior=room.row
  await click(b,'#phrase')
  await wait(70)
  assert(room.pending.length>0)
  await click(b,'#plug')
  await peerCount(a,1)
  await click(b,'#plug')
  await peerCount(a,2)
  await wait(400)
  await idle(a)
  assert.equal(room.pending.length,0)
  assert.equal(room.trace.filter(m=>m.row>prior && m.to==='voices' && m.kind==='received').length,0)
  await a.selectOption('#delay','0')
  await click(a,'#record')
  await click(b,'#studio')
  await expect(a,'#take','8 MIDI')
  await click(a,'#record')
  await idle(a)
  const {studio}=await import('./web/studio.mjs')
  const trace=await download(b)
  const heard=trace.filter(m=>m.kind==='received' && m.to==='voices').slice(-8)
  assert.deepEqual(heard.map(m=>m.bytes),studio.map(e=>e.bytes))
  assert.deepEqual(heard.map(m=>Math.round(m.due-heard[0].due)),studio.map(e=>e.offset-64))
  result.r19={received:heard.length,offsetsMs:studio.map(e=>e.offset),bytes:heard.map(m=>m.bytes)}
  await click(a,'#replay')
  await count(a,1)
  await wait(900)
  await idle(a)
  assert.deepEqual(room.trace.filter(m=>m.kind==='received' && m.to==='voices').slice(-8).map(m=>m.bytes),studio.map(e=>e.bytes))
  console.log('Guarded return, delay cancellation and retained R19 phrase record and replay passed')
}
async function loss(host,a,b,browser) {
  stop()
  const room=host.room
  const synth=[...room.peers].find(p=>p.role==='synth')
  for(let i=0;i<3;i++) {
    const duplicate=await page(browser,host.url)
    await duplicate.waitForURL(host.url+'?surface')
    await peerCount(duplicate,3)
    await level(duplicate,84)
    assert.equal(await duplicate.locator('#session').isVisible(),false)
    await duplicate.close()
    await peerCount(a,2)
    assert(room.peers.has(synth))
  }
  const lost=await generation(b)
  const {seen}=[...room.peers].find(p=>p.gen===lost)
  // Simulate process suspension. Keep the socket open and drop only heartbeat replies.
  await b.evaluate(()=>{
    const ws=sockets.at(-1), send=ws.send.bind(ws)
    ws.send=data=>{if(JSON.parse(data).type!=='alive') send(data)}
  })
  await click(a,'#hold')
  await click(b,'#hold')
  await count(a,6)
  await a.locator('#voices').filter({hasText:'3 held'}).waitFor({timeout:11500})
  const expired=room.trace.find(e=>e.kind==='expired' && e.gen===lost)
  assert(expired && expired.time-seen>=8000)
  await peerCount(a,2)
  await expect(b,'#status','connected')
  const rejoined=await generation(b)
  assert(rejoined>lost)
  await level(b,84)
  await expect(b,'#lights','0 note')
  await expect(a,'#lights','3 note')
  assert.equal(await b.locator('#hold').getAttribute('aria-pressed'),'false')
  await click(a,'#hold')
  await idle(a)
  result.timeout={lost,rejoined,expiredAfterMs:round(expired.time-seen),remainingVoices:3}
  console.log('Duplicate session, missed heartbeat and fresh controller passed',result.timeout)
}
const round=n=>Number(n.toFixed(2))
function stats(values) {
  const sorted=values.toSorted((a,b)=>a-b)
  const rank=n=>round(sorted[Math.ceil(sorted.length*n)-1])
  return {n:values.length,median:rank(.5),p95:rank(.95),max:rank(1)}
}
const summarize=trials=>({
  latenessMs:stats(trials.flat()),
  absIntervalErrorMs:stats(trials.flatMap(v=>v.slice(1).map((t,i)=>Math.abs(t-v[i])))),
  delaysMs:trials.map(v=>v.map(round))
})

async function delivery(host,a,b,browser) {
  const {phrase,pitches}=await import('./web/phrase.js')
  const notes=phrase.map(e=>e.bytes)
  const lights=notes.map(([,key,velocity])=>[150,pitches.indexOf(key),velocity?21:0])
  const baseline=JSON.parse(fs.readFileSync('fixtures/browser.json'))
  for (const [port,bytes] of [['voices',notes],['pads',lights]]) {
    const replay=baseline.replay.filter(m=>m.kind==='received' && m.to===port)
    assert.deepEqual(replay.map(m=>m.bytes),bytes)
  }
  const offsets=result.targetsMs=phrase.map(e=>e.offset)
  const statsByRun=result.runs={}
  const ports=['capture','voices','pads']
  for (const file of ['timing','timing-render']) {
    const {trials,targetsMs,browser,render}=JSON.parse(fs.readFileSync('fixtures/'+file+'.json'))
    assert.deepEqual(targetsMs,offsets)
    const midi={}
    for (const port of ports) {
      const trialsMs=trials.flatMap(row=>row.midi[port].delaysMs)
      midi[port]=summarize(trialsMs)
      delete midi[port].delaysMs
    }
    statsByRun['retained-'+file]={browser,render,midi}
  }

  async function measure(label,controller,read,delay=0,generations) {
    const logs={capture:[],voices:[],pads:[]}
    if (generations) logs.sessionPads=[]
    const expected=notes.length*Object.keys(logs).length
    let mark=generations?host.room.row:0
    for (let run=0;run<3;run++) {
      stop()
      await click(controller,'#phrase')
      await wait(2150+3*delay)
      const rows=(await read()).filter(m=>m.row>mark && m.kind==='received')
      assert.equal(rows.length,expected,label+' trial '+run)
      mark=rows.at(-1).row
      for (const [port,log] of Object.entries(logs)) {
        const pads=port==='pads'||port==='sessionPads'
        const frames=rows.filter(m=>m.to===(pads?'pads':port) && (!pads||!generations||m.gen===generations[port]))
        assert.deepEqual(frames.map(m=>m.bytes),pads?lights:notes)
        assert.deepEqual(frames.map(m=>round(m.due-frames[0].due)),offsets)
        assert(frames.every((m,i)=>!i || (m.seq>frames[i-1].seq && m.received>=frames[i-1].received)))
        const diffs=frames.map(m=>m.received-m.due)
        const hops=pads?3:port==='voices'?2:1
        if (delay) assert(Math.min(...diffs)>=hops*delay-1)
        log.push(diffs)
      }
    }
    const midi=Object.fromEntries(Object.entries(logs).map(([k,runs])=>[k,summarize(runs)]))
    const receipts=expected*3
    statsByRun[label]={delayPerHopMs:delay,receipts,midi}
    console.log(label,receipts,'ordered receipts. p95 lateness and absolute interval error in ms')
    for (const [port,report] of Object.entries(midi))
      console.log(port,report.latenessMs.p95,report.absIntervalErrorMs.p95)
  }
  if(await b.isChecked('#mirror')) await click(b,'#mirror')
  const ctx=await browser.newContext({permissions:[],serviceWorkers:'block'})
  try {
    const path=host.url+'r10/'
    const ctrl=await page(ctx,path)
    await page(ctx,path+'sequencer.html')
    await page(ctx,path+'synth.html')
    await expect(ctrl,'#status','3 / 3 online')
    await measure('R10',ctrl,()=>download(ctrl))
  } finally { await ctx.close() }

  const generations={pads:await generation(b),sessionPads:await generation(a)}
  for (const delay of [0,12,35]) {
    await b.selectOption('#delay',String(delay))
    await a.locator('#delay option:checked').filter({hasText:delay?delay+' ms':'Off'}).waitFor({state:'attached'})
    await measure('R11-'+delay,b,()=>host.room.trace,delay,generations)
    await idle(a)
    for (const surface of [a,b]) await expect(surface,'#lights','0 note')
    assert.equal(host.room.pending.length,0)
    for (const peer of host.room.peers) assert.equal(peer.inflight.size,0)
  }
}
async function layouts(host,a,b) {
  stop()
  const widths=result.widths=[350,390,768,1024,1200,1380]
  for (const width of widths) {
    for (const p of [a,b]) {
      await p.setViewportSize({width,height:900})
      const dims=await p.evaluate(()=>[document.documentElement.scrollWidth,innerWidth])
      assert.equal(dims[0],dims[1],p.url()+' horizontal overflow at '+width)
    }
    if (width===390) await b.screenshot({path:'phone.png',fullPage:true})
  }
  const last=await generation(b)
  await click(b,'#connection')
  await peerCount(a,1)
  await click(b,'#connection')
  await peerCount(a,2)
  await level(b,84)
  assert((await generation(b))>last)
  await click(b,'#hold')
  await count(a,3)
  await expect(b,'#lights','3 note')
  const link=new URL(host.url).origin+'/minimidi'
  await b.locator('.brand').press('Enter')
  await b.waitForURL(link)
  await idle(a)
  await peerCount(a,1)
  await expect(a,'#lights','0 note')
  await click(a,'.brand svg')
  await a.waitForURL(link)
  await wait(100)
  assert.equal(host.room.peers.size,0)
  assert.equal(host.room.pending.length,0)
  console.log('Both layouts, manual reconnect, keyboard and pointer Labs links, leaving mid-chord passed')
}
async function main(){
  stop()
  const {listen}=await import('./server.mjs')
  const host=await listen({baseline:true})
  const browsers=[]
  try {
    await handshake(host)
    for (let i=0;i<2;++i) browsers.push(await chromium.launch({args}))
    result.chromium=browsers[0].version()
    const a=await page(browsers[0],host.url)
    await peerCount(a,1)
    const b=await page(browsers[1],host.url+'?surface')
    await controls(host,a,b)
    await loss(host,a,b,browsers[1])
    await delivery(host,a,b,browsers[0])
    await layouts(host,a,b)
    assert.deepEqual(result.errors,[])
    // Keep individual phrases legible in the committed evidence.
    const report=JSON.stringify(result,null,2).replace(/\[[\d.,\s-]+\]/g,m=>JSON.stringify(JSON.parse(m)))
    fs.writeFileSync('timing.json',report+'\n')
  } finally {
    await Promise.all(browsers.map(b=>b.close()))
    await host.stop()
    if(result.errors.length) console.log(result.errors)
  }
}
main().catch(e=>{console.error(e);process.exitCode=1})
