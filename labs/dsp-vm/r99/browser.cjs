const assert = require('node:assert/strict')
const fs = require('node:fs')
const {pathToFileURL} = require('node:url')
const {chromium} = require('playwright')
const previewServer = require('../tests/preview-server.cjs')
const refs=fs.readFileSync('r99/results/render.csv','utf8').trim().split('\n').slice(1)
const hashes = Object.fromEntries(refs.map(row=>[row.split(',')[0],row.split(',')[3]]))
const root = new URL(process.argv[2]||'http://127.0.0.1:8101/')
async function check(browser,url,width,live){
  const page=await browser.newPage({viewport:{width,height:900}})
  const errors=[]
  page.setDefaultTimeout(7500)
  page.on('pageerror',e=>errors.push(e.message))
  page.on('response',r=>{if(r.status()>=400)errors.push(r.url())})
  await page.route('**/minimidi',route=>route.fulfill({contentType:'text/html',body:'<title>Menu</title>'}))
  await page.addInitScript(()=>{
    window.outputs=[]
    window.inputs=[]
    const connect=AudioNode.prototype.connect
    AudioNode.prototype.connect=function(destination,...args){
      if(destination===this.context.destination){
        outputs.push(this)
        const silence=this.context.createGain()
        silence.gain.value=0
        connect.call(silence,destination)
        destination=silence
      }
      if(this instanceof AudioWorkletNode){
        const analyser=this.context.createAnalyser()
        inputs.push(analyser)
        connect.call(this,analyser)
        return connect.call(analyser,destination,...args)
      }
      return connect.call(this,destination,...args)
    }
    window.level=()=>{
      if(!inputs.length) return 0
      const samples=new Float32Array(2048)
      inputs[0].getFloatTimeDomainData(samples)
      return Math.max(...samples.map(Math.abs))
    }
  })
  await page.goto(url.href)
  const hash=name=>page.waitForFunction(h=>document.querySelector('main').dataset.hash===h,hashes[name])
  await hash('full')
  assert.equal(await page.evaluate(()=>outputs.length),0)
  assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
  await page.click('#soundToggle')
  assert.equal(await page.evaluate(()=>outputs.length),0)
  await page.click('#play')
  await page.waitForFunction(()=>parseFloat(document.querySelector('#cursor').style.left)>1)
  assert.deepEqual(await page.evaluate(()=>outputs.map(b=>b.gain.value)),[1])
  assert.equal(await page.evaluate(()=>{document.querySelector('#soundToggle').click();return outputs[0].gain.value}),0)
  await page.click('#stop')
  await page.click('#soundToggle')
  const [file]=await Promise.all([page.waitForEvent('download'),page.click('#wav')])
  assert.equal(Buffer.compare(fs.readFileSync(await file.path()),fs.readFileSync('build-r99/full.wav')),0)
  await page.click('[data-bank="1"]')
  await hash('flash')
  await page.click('[data-bank="0"]')
  await page.selectOption('#body','0')
  await hash('synth')
  await page.click('[data-bank="2"]')
  await hash('simple')
  await page.selectOption('#body','1')
  await hash('full')
  for(const [id,value,state] of [['tone',18,'dark'],['tone',86,'full'],['send',0,'dry']]){
    await page.locator('#'+id).evaluate((b,v)=>{b.value=v;b.dispatchEvent(new Event('input'))},value)
    await hash(state)
  }
  if(live){
    await page.click('h1')
    await page.keyboard.down('s')
    await page.keyboard.down('f')
    await page.keyboard.down('h')
    await page.waitForFunction(()=>level()>.001)
    await page.keyboard.down('Space')
    for(const n of 'sfh') await page.keyboard.up(n)
    await page.waitForTimeout(500)
    assert.ok(await page.evaluate(()=>level()>.001))
    await page.keyboard.up('Space')
    await page.waitForFunction(()=>level()===0)
    await page.click('[data-strip="5"]')
    await page.keyboard.down('a')
    await page.waitForFunction(()=>level()>.001)
    await page.keyboard.up('a')
    for (const vel of [32,64,96,127]) {
      await page.click('[data-vel="'+vel+'"]')
      await page.keyboard.press('1')
      assert.equal(await page.textContent('#status'),'Kick · '+vel)
    }
    await page.keyboard.press('Escape')
    await page.waitForFunction(()=>level()===0)
    assert.equal(await page.evaluate(()=>inputs.length),1)
  }
  if(url.protocol!=='file:'){
    await page.locator('header a').first().press('Enter')
    await page.waitForURL(new URL('/minimidi',url).href)
    assert.equal(await page.title(),'Menu')
  }
  assert.deepEqual(errors,[])
  console.log(width,url.protocol,live?'live WASM chord, pedal, Halo, pads and silence':'preview','· 6 PCM hashes, WAV, mute and layout passed')
  await page.close()
}
;(async()=>{
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-background-networking']})
  const local=await previewServer(root)
  try {
    await check(browser,new URL('reed.html',root),375,false)
    await check(browser,new URL('reed.html',local.url),1280,true)
    await check(browser,pathToFileURL('dist/reed.html'),375,true)
  } finally {await browser.close();local.close()}
})().catch(err=>{console.error(err);process.exitCode=1})
