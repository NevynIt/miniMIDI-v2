// Run only against the served lab or its local gallery mirror with the browser muted.
const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const fs=require('node:fs')
const root=new URL(process.argv[2]||'http://localhost:8101/')
const url=new URL('octave.html',root)
const files={}
function expected(file,part,count=480000){
  files[file] ||= fs.readFileSync('build-r119/'+file+'.pcm')
  let hash=2166136261
  for(let i=part*count;i<(part+1)*count;i++)
    hash=Math.imul(hash^files[file].readUInt16LE(i*2),16777619)>>>0
  return hash
}
async function run(browser,width){
  const page=await browser.newPage({viewport:{width,height:900}})
  page.setDefaultTimeout(7500)
  const errors=[]
  page.on('pageerror',e=>errors.push(String(e)))
  page.on('response',r=>{if(r.status()>=400) errors.push(r.url())})
  await page.route('**/*',route=>{
    const u=route.request().url()
    if(u===new URL('/minimidi',root).href) return route.fulfill({body:'Menu'})
    if(u.startsWith(root.href)) return route.continue()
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
      const x=this.buffer
      const ch=Array.from({length:x.numberOfChannels},(_,i)=>x.getChannelData(i))
      let hash=2166136261
      for(let i=0;i<x.length;i++)
        for(const lane of ch) hash=Math.imul(hash^((lane[i]*32768)&65535),16777619)>>>0
      played.push({hash,offset:args[1],hz:x.sampleRate,loop:this.loop})
      start.apply(this,args)
    }
  })
  await page.goto(new URL('demos.html',root).href)
  await page.click('[href="octave.html"]')
  await page.waitForSelector('main:not([inert])')
  assert.equal(page.url(),url.href)
  assert.deepEqual(await page.evaluate(()=>[played.length,buses.length,labSound.enabled]),[0,0,false])
  assert.equal(await page.textContent('#peak'),'-12.0 dBFS')
  const layout=async()=>{
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth &&
      [...document.querySelectorAll('header a,header button,.switches input,.switches output,.segments button')].every(e=>{
        const r=e.getBoundingClientRect()
        return r.left>=0 && r.right<=innerWidth && r.width>=15
      })))
  }
  await layout()
  await page.click('#soundToggle')
  assert.equal(await page.evaluate(()=>played.length),0)
  await page.click('#play')
  const last=async()=>await page.evaluate(()=>played.at(-1))
  assert.equal((await last()).hash,expected('full',3))
  assert.equal((await last()).hz,48000)
  assert.equal(await page.evaluate(()=>buses[0].gain.value),1)
  await page.waitForFunction(()=>+document.getElementById('seek').value>50)
  await page.click('#loop')
  assert.ok((await last()).loop)
  await page.click('[data-fault="4"]')
  assert.equal((await last()).hash,expected('lost-c',3))
  await page.click('#jump')
  assert.equal((await last()).offset,2)
  await page.waitForFunction(()=>+document.getElementById('seek').value>=2260)
  assert.equal(await page.locator('.scope.gap').count(),2)
  await page.click('#play')
  await page.screenshot({path:'build-r119/drop-'+width+'.png',fullPage:true})
  await page.selectOption('#where','1')
  await page.click('[data-fault="6"]')
  assert.match(await page.textContent('#explain'),/3.375/)
  await page.click('#play')
  assert.equal((await last()).hash,expected('input-bc',3))
  await page.click('#play')
  await page.selectOption('#where','0')
  await page.click('[data-fault="0"]')
  await page.click('#restart')
  await page.click('#play')
  for(const [part,index] of [[1,0],[2,1],[4,2]]){
    await page.click('[data-part="'+part+'"] .solo')
    assert.equal((await last()).hash,expected('full',index))
  }
  await page.click('[data-part="4"] .solo')
  await page.selectOption('#room','1')
  assert.equal((await last()).hash,expected('long',3))
  await page.click('[data-part="4"] .mute')
  await page.click('[data-part="2"] .mute')
  assert.equal((await last()).hash,expected('full',0))
  await page.click('#reset')
  assert.equal((await last()).hash,expected('full',3))
  await page.locator('#voice').press('Home')
  await page.locator('#wet').press('Home')
  await page.waitForFunction(()=>document.querySelector('output[for=wet]').value==='0')
  assert.equal((await last()).hash,expected('full',0))
  for(let n=0;n<4;n++){
    await page.click('[data-hit="'+n+'"]')
    assert.equal((await last()).hash,expected('hit',n,16800))
    assert.match(await page.textContent('#check'),/Exact reconstruction/)
  }
  assert.ok(await page.evaluate(()=>{
    document.querySelector('#soundToggle').click()
    return !labSound.enabled && buses.every(x=>x.gain.value===0)
  }))
  for(let n=0;n<8;n++){
    await page.selectOption('#kit',{index:n})
    await page.selectOption('#tune',String([0,5,4][n%3]))
    assert.match(await page.textContent('#check'),/Exact reconstruction/)
  }
  await page.click('main > details > summary')
  assert.equal(await page.locator('tbody tr').count(),3)
  assert.match(await page.textContent('tbody'),/134,896/)
  await layout()
  assert.deepEqual(errors,[])
  await page.locator('.brand a').press('Enter')
  await page.waitForURL(new URL('/minimidi',root).href)
  console.log(width+'px · full, gap, 3 solos, dry, long, gains, scrub, loop, 4 drum paths, mute and home passed')
  await page.close()
}
;(async()=>{
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-background-networking']})
  try{for(const width of [375,1280,320]) await run(browser,width)}
  finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
