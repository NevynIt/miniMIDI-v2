// Run from the assembled runner. No external requests, ports or audio devices.
const assert=require('node:assert/strict')
const {chromium}=require('playwright')
const {readFileSync:read,writeFileSync:write,mkdtempSync,rmSync}=require('node:fs')
const {execFileSync}=require('node:child_process')
const {crc32}=require('node:zlib')
const {tmpdir}=require('node:os')
const {resolve,join}=require('node:path')
const {createHash}=require('node:crypto')
const sha=data=>createHash('sha256').update(data).digest('hex')
const wait=(p,id,text)=>p.locator(id).filter({hasText:text}).waitFor()
const active=(p,n)=>p.waitForSelector('#slots button:nth-child('+n+').loaded')
const choose=(p,n)=>p.click('#slots button:nth-child('+n+')')
const load=async(p,n)=>{await choose(p,n);await p.click('#load')}
const key=(p,n)=>p.locator('apc-key-25 [aria-label$="MIDI note '+n+'"]')
const pad=(p,n)=>p.locator('apc-key-25 [aria-label^="Pad '+n+',"]')
const peak=p=>p.evaluate(()=>window.peak)
const errors=[]
async function client(browser,url,blocked=false){
  const p=await browser.newPage({permissions:[],serviceWorkers:'block'})
  p.setDefaultTimeout(5000)
  // Run direct function evaluations without weakening the room CSP.
  p.until=async fn=>{
    const limit=Date.now()+5000
    do{
      if(await p.evaluate(fn))return
      await p.waitForTimeout(10)
    }while(Date.now()<limit)
    throw Error('Timed out '+fn)
  }
  p.on('pageerror',e=>errors.push(String(e)))
  p.on('console',m=>{if(m.type()==='error')errors.push(m.text())})
  await p.route('**/*',r=>{
    const u=new URL(r.request().url())
    if(u.origin===new URL(url).origin&&r.request().method()==='GET'&&!u.hash){
      if(u.pathname==='/minimidi')return r.fulfill({body:'Labs index'})
      return r.continue()
    }
    errors.push(u.href)
    return r.abort()
  })
  await p.addInitScript(deny=>{
    if(deny)Object.defineProperty(window,'localStorage',{get(){throw Error('Storage denied')}})
    for(const k of ['mediaDevices','requestMIDIAccess','usb','serial','hid','bluetooth'])
      Object.defineProperty(navigator,k,{get(){throw Error('Unexpected access '+k)}})
    window.contexts=[]
    window.peak=0
    const connect=AudioNode.prototype.connect
    AudioNode.prototype.connect=function(node,...rest){
      return connect.call(this,node===this.context.destination?this.context.createAnalyser():node,...rest)
    }
    const start=AudioBufferSourceNode.prototype.start
    AudioBufferSourceNode.prototype.start=function(...args){
      for(const row of [0,1])for(const v of this.buffer.getChannelData(row))peak=Math.max(peak,Math.abs(v))
      return start.apply(this,args)
    }
    window.AudioContext=class extends AudioContext{
      constructor(options){super({...options,sinkId:{type:'none'}});contexts.push(this)}
    }
    window.sent=[]
    window.seen=[]
    window.ticks=[]
    window.WebSocket=class extends WebSocket{
      constructor(...args){
        super(...args)
        window.socket=this
        this.addEventListener('message',e=>{
          const m=JSON.parse(e.data)
          if(m.type==='tick'){
            ticks.push([m.block,m.hash])
            queueMicrotask(()=>{
              const cursor=document.querySelector('#position').textContent
              const i=+cursor.match(/Step (\d+)/)?.[1]-1
              const lamp=location.search==='?B'?8+i:8*(i%4)+2
              const raw=(4-Math.floor(lamp/8))*8+lamp%8
              seen.push([m.block,cursor,document.querySelector('#steps .window')?.textContent,
                document.querySelector('#apc').led(raw)?.color])
            })
          }else if(m.type==='sync')window.epoch=m.epoch
        })
      }
      send(s){sent.push(JSON.parse(s));super.send(s)}
    }
  },blocked)
  const response=await p.goto(url)
  assert.match(response.headers()['permissions-policy'],/microphone=\(\).*midi=\(\).*usb=\(\)/)
  return p
}
async function download(p,id){
  const file=p.waitForEvent('download')
  await p.click(id)
  return read(await (await file).path())
}
async function run(){
  const {listen}=await import('./server.mjs')
  const live=process.argv.includes('--live')
  const app=live?null:await listen()
  const base=live?'http://127.0.0.1:8106/minimidi/virtual-rig/r11/':app.url
  const browsers=[]
  const scratch=mkdtempSync(join(tmpdir(),'duet-'))
  let a,b
  try{
    assert.match(await (await fetch(base)).text(),/href="crossing.html"/)
    for(let i=0;i<2;i++)browsers.push(await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input','--disable-background-networking']}))
    console.log('Node',process.version,'two Chromium',browsers[0].version(),'processes',live?'Labs 8106':'loopback','output disconnected')
    a=await client(browsers[0],base+'crossing.html')
    await wait(a,'#status','Seat A')
    const invite=await a.locator('#open').evaluate(b=>b.href)
    await a.until(()=>ticks.length>3)
    assert(await a.evaluate(()=>ticks.every(x=>!x[1])&&contexts.length===0))
    await a.click('#listen')
    await a.click('#high',{delay:100})
    await a.until(()=>peak>0)
    b=await client(browsers[1],invite,true)
    await wait(b,'#status','Seat B')
    await a.waitForSelector('#b.on')
    await b.waitForSelector('#a.on')
    assert.equal(await b.evaluate(()=>contexts.length),0)
    const dup=await client(browsers[1],invite)
    await wait(dup,'#notice','Role already in use')
    await dup.close()
    await b.evaluate(()=>{
      socket.send(JSON.stringify({type:'action',epoch,op:['midi',101,144,61,90]}))
      socket.send(JSON.stringify({type:'action',epoch,op:['sound',1]}))
      socket.send(JSON.stringify({type:'action',epoch,op:['project',1]}))
      socket.send(JSON.stringify({type:'action',epoch,op:['command',0,1]}))
    })
    await wait(b,'#notice','Outside this seat')
    assert.equal(await b.evaluate(()=>contexts.length),0)
    console.log('1 quiet start, built-in G4 peak',await peak(a),'distinct seats, duplicate refused, foreign port, project and sound commands denied')
    await load(a,10);await active(b,10)
    await load(b,2);await active(a,2)
    await wait(a,'#keys','2 layers')
    await b.click('#up')
    for(const p of [a,b])await wait(p,'#master','86')
    await a.click('#kick',{delay:75})
    await b.click('#listen')
    await b.click('#low',{delay:90});await b.click('#high',{delay:90})
    await b.until(()=>peak>0)
    await b.click('#listen')
    await b.until(()=>contexts.at(-1).state==='closed')
    assert(await a.evaluate(()=>contexts[0].state==='running'&&localStorage.getItem('minimidi.sound')==='on'))
    await b.getByText('Voice',{exact:true}).click()
    await pad(b,26).click()
    await key(a,64).click({delay:100})
    await wait(b,'#keys','1 layer')
    await wait(a,'#keys','2 layers')
    console.log('2 A ch 10, B P85 C3 + G4, master 83 → 86, Brass on B, A layered keys, B digital peak',await peak(b),'mute with storage denied')
    await a.getByText('Steps',{exact:true}).click()
    await b.getByText('32 steps',{exact:true}).click()
    await a.click('#system')
    await wait(b,'#play','Stop')
    await a.click('#steps button:nth-child(3)')
    await a.until(()=>position.textContent.includes('Step 3 ·'))
    await pad(a,10).hover()
    await a.mouse.down()
    await a.until(()=>position.textContent.includes('Step 5 ·'))
    await a.evaluate(()=>apc.dispatchEvent(new CustomEvent('midioutput',{detail:{cable:0,bytes:[144,71,117]}})))
    await a.mouse.up()
    await a.evaluate(()=>apc.dispatchEvent(new CustomEvent('midioutput',{detail:{cable:0,bytes:[128,71,0]}})))
    await b.until(()=>seen.some(r=>r[1].includes('Step 9 ·')))
    await b.click('#steps button:nth-child(32)')
    await a.until(()=>seen.some(r=>r[1].includes('Step 32 ·'))&&position.textContent.includes('Step 1 ·'))
    await b.click('#play')
    await wait(a,'#play','Play')
    await pad(a,5).click()
    for(const p of [a,b]){
      const rows=await p.evaluate(()=>seen)
      for(const n of [4,5,8,9,32,1])assert(rows.some(([,pos,first,color])=>
        pos.includes('Step '+n+' ·')&&+first===1+4*Math.floor((n-1)/4)&&color==='#FFFFFF'),n)
    }
    const score=await download(b,'#save')
    const at=score.indexOf('SQP1')
    assert(at>0)
    const slots=score[at+5],rows=score.readUInt16LE(at+6)
    const first=at+29+8*slots+8*22+8*slots*27+score[at+8]*10
    const edited=Array.from({length:rows},(_,j)=>score.subarray(first+j*21,first+j*21+21))
      .filter(row=>row[12]===2*slots&&row[18]===71)
    assert.equal(edited.length,1)
    assert.equal(edited[0].readUInt32LE(4),3*720000)
    console.log('3 B saved A’s key 71 at step 4, both APC lamps checked. System start, socket transport 4 → 5, 8 → 9 and jump 32 → 1, Steps hold and 32-step observer, stopped browse')
    await a.click('#run')
    for(const p of [a,b]){
      await wait(p,'#checks','6 passed')
      await wait(p,'#results','A matched')
      await wait(p,'#results','B matched')
    }
    const saved=await download(b,'#print')
    assert.deepEqual(saved,read('web/After.mmp'))
    const edit=await download(a,'#edit')
    assert.equal(sha(edit),'7f4221909c38c52b29cd113e16a18a382d56429bf6afec7c80726da872924230')
    console.log('4 two replay receipts, blocks 480 / 127, 59 events, 400000 stereo frames, print SHA-256',sha(saved))
    const common=await a.evaluate(()=>ticks)
    const second=new Map(await b.evaluate(()=>ticks))
    const shared=common.filter(([i])=>second.has(i))
    assert(shared.length>=40&&shared.some(([,hash])=>hash))
    for(const [i,hash] of shared)assert.equal(hash,second.get(i))
    console.log('Matching live block fingerprints across both clients',shared.length)
    await a.click('#preview')
    await wait(a,'#preview','Stop preview')
    await a.click('#preview')
    await load(a,3)
    await wait(b,'#notice','Disable another instrument')
    await active(b,2)
    await choose(a,2);await a.click('#free')
    await load(b,3);await active(a,3)
    await a.click('#pedal')
    await a.focus('#high')
    await a.keyboard.down('Space')
    await b.until(()=>ticks.at(-1)[1]!==0)

    await a.evaluate(()=>socket.close())
    await wait(b,'#notice','Ports released')
    await b.until(()=>ticks.slice(-4).every(x=>!x[1]))
    await a.keyboard.up('Space')
    await a.reload()
    await wait(a,'#status','Seat A')
    await active(a,3)
    await wait(a,'#master','86')
    assert(await a.evaluate(()=>contexts.length===0&&listen.textContent==='Mute sound'))
    await a.click('#high',{delay:90})
    await a.until(()=>peak>0)
    await b.click('#panic')
    await wait(a,'#panic','Resume')
    await a.until(()=>ticks.slice(-3).every(x=>!x[1]))
    await b.evaluate(()=>socket.send(JSON.stringify({type:'action',epoch,op:['midi',104,144,65,112]})))
    await wait(b,'#notice','Stale gesture')
    await a.click('#panic')
    await wait(b,'#panic','Panic')
    await a.evaluate(()=>window.peak=0)
    await key(b,67).click({delay:110})
    await a.until(()=>peak>0)
    console.log('5 capacity refusal, free and retry, socket loss under sustain, silent tail, rejoin and shared patch, Panic, stale epoch and recovery')
    await a.click('#after')
    await wait(b,'#rack','Take 2')
    await wait(b,'#play','Play')
    await a.evaluate(()=>window.peak=0)
    await b.click('#tape')
    await a.until(()=>peak>0)
    await b.click('#stopTape')
    const file=async data=>a.setInputFiles('#file',{name:'Only-mine.mmp',mimeType:'application/octet-stream',buffer:data})
    const missing=Buffer.from(saved)
    const i=missing.indexOf('Dusk.wav')
    assert(i>=0&&i<1020)
    missing.write('Gone.wav',i)
    missing.writeUInt32LE(crc32(missing.subarray(0,1020)),1020)
    await file(missing)
    await wait(a,'#notice','Dusk.wav')
    await wait(a,'#status','Seat A')
    await file(read('web/After.mmp'))
    await wait(a,'#status','Private rehearsal')
    await wait(b,'#notice','Ports released')
    await a.selectOption('#program','6')
    await choose(a,1);await a.click('#load')
    await wait(a,'#notice','Hybrid')
    const hybrid=await download(a,'#save')
    assert.deepEqual(sha(hybrid),sha(edit))
    write(join(scratch,'Room.mmp'),hybrid)
    write(join(scratch,'Return.mmp'),edit)
    for(const name of ['Room.mmp','Return.mmp'])
      console.log(name,execFileSync(resolve('check'),[name],{cwd:scratch,encoding:'utf8'}).trim())
    assert(await a.evaluate(()=>sent.every(s=>JSON.stringify(s).length<120&&!JSON.stringify(s).includes('Only-mine'))))
    console.log('6 refused missing Dusk, native → private browser edit → native',hybrid.length,'bytes, SHA-256',sha(hybrid))
    await a.click('#listen')
    await a.until(()=>contexts.at(-1).state==='closed')
    for(const width of [320,375,780,1280]){
      await b.setViewportSize({width,height:800})
      assert(await b.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'layout '+width)
    }
    await a.focus('.brand')
    await a.keyboard.press('Enter')
    await a.waitForURL(new URL('/minimidi',base).href)
    assert.deepEqual(errors,[])
    console.log('Margins 320–1280, Labs keyboard link, local mute, no device APIs. PASS')
  }catch(e){
    for(const p of [a,b])if(p)console.error(await p.evaluate(()=>[status.textContent,document.getElementById('status').textContent,notice.textContent,keys.textContent,position.textContent,rack.textContent,checks.textContent,sent.slice(-5)]).catch(()=>null))
    console.error(errors)
    throw e
  }finally{
    await Promise.all(browsers.map(b=>b.close()))
    await app?.stop()
    rmSync(scratch,{recursive:true})
  }
}
run().catch(e=>{console.error(e);process.exitCode=1})
