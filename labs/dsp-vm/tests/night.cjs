// As served, in a secure browser origin, through a real AudioWorklet. No
// hardware sink. Feed every asset from this lab's running container server.
const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const root=new URL(process.argv[2]||'http://localhost:8101/')
// Worklet fetches may bypass Playwright's page route. Loopback supplies a
// secure context with the same nested URLs as the HTTPS lab.
const http=require('node:http')
const prefix='/minimidi/dsp-vm/'
const local=http.createServer(async(req,res)=>{
  const path=req.url.slice(prefix.length)
  if(!req.url.startsWith(prefix)||!/^(assets-[a-f0-9]+\/)?[\w.-]+$/.test(path)) {
    res.writeHead(404);res.end();return
  }
  const src=await fetch(new URL(path,root))
  res.writeHead(src.status,{'Content-Type':src.headers.get('content-type')})
  res.end(Buffer.from(await src.arrayBuffer()))
})

;(async()=>{
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-background-networking']})
  try {
    await new Promise(resolve=>local.listen(0,'127.0.0.1',resolve))
    const origin='http://127.0.0.1:'+local.address().port+prefix
    const page=await browser.newPage({viewport:{width:375,height:855},hasTouch:true})
    page.setDefaultTimeout(6000)
    const errors=[]
    page.on("console",msg=>console.log(msg.text()))
    page.on("requestfailed",req=>console.log(req.url(),req.failure()))
    page.on('pageerror',e=>{errors.push(e.message);console.error(e.message)})
    await page.addInitScript(()=>{
      const Native=AudioWorkletNode
      window.AudioWorkletNode=class extends Native {
        constructor(...args) {
          super(...args)
          window.worklet=this
          this.onprocessorerror=()=>{throw new Error('Processor failed')}
        }
      }
      window.AudioContext=class {
        constructor() {
          const ac=window.offline=new OfflineAudioContext(2,61440,48000)
          ac.close=()=>{}
          window.advance=ac.resume.bind(ac)
          ac.resume=()=>Promise.resolve()
          return ac
        }
      }
      window.Audio=class {pause(){}}
    })
    await page.goto(origin+'night.html')
    await page.waitForSelector('main:not([inert])')
    await page.keyboard.down('Space')
    await page.keyboard.down('s')
    await page.waitForFunction(()=>window.worklet)
    await page.evaluate(async()=>{
      window.stops=Array.from({length:8},(_,i)=>offline.suspend((i+1)*6144/48000))
      window.done=offline.startRendering()
      await stops[0]
    })
    const step=async n=>page.evaluate(async n=>{await advance();await stops[n]},n)
    const status=async re=>{
      // The offline renderer can suspend before the main thread has
      // dispatched the worklet's final meter message.
      await page.waitForFunction(source=>new RegExp(source).test(document.querySelector('#what').textContent),re.source)
      const text=await page.textContent('#what')
      assert.match(text,re)
      console.log(text)
    }
    await status(/Soft Keys · 1 live/)
    await page.keyboard.up('s')
    await page.keyboard.press('2')
    await page.keyboard.down('d')
    await step(1)
    await status(/Reed · 2 live/)
    await page.keyboard.up('d')
    await page.keyboard.press('3')
    await page.keyboard.down('h')
    await step(2)
    await status(/Halo · 3 live/)
    await page.keyboard.up('h')
    await page.selectOption('#card','2')
    await step(3)
    await status(/Chime.wav missing · Soft Keys · 2 live/)
    await page.keyboard.up('Space')
    await page.selectOption('#card','0')
    await step(4)
    await status(/No card · Soft Keys/)
    await page.selectOption('#card','1')
    await page.keyboard.press('4')
    // The next key must target the kit before another render callback.
    assert.equal(await page.locator('.drum').count(),8)
    assert.equal(await page.locator('[data-code="a"]').getAttribute('data-key'),'36')
    await step(5)
    await status(/Pocket · 0 live/)
    await page.tap('.drum:first-child')
    await step(6)
    await page.click('#panic')
    await step(7)
    await status(/Pocket · 0 live/)
    const peaks=await page.evaluate(async()=>{
      await advance()
      const result=await done
      const x=result.getChannelData(0), y=result.getChannelData(1)
      if(!x.every((v,i)=>Number.isFinite(v)&&v===y[i])) throw Error('stereo mismatch')
      return stops.map((_,i)=>Math.max(...x.subarray(i*6144,(i+1)*6144).map(Math.abs)))
    })
    assert.ok(peaks.slice(0,4).every(v=>v>0) && peaks[6]>0 && peaks[7]===0,JSON.stringify(peaks))
    assert.deepEqual(errors,[])
    console.log("OfflineAudioContext · keyboard, pedal, switch, missing WAV, reconnect, touch kit and panic passed")
  } finally {await browser.close();local.close()}
})().catch(err=>{console.error(err);process.exitCode=1})
