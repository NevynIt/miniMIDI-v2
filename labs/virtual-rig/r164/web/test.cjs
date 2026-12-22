const assert=require('node:assert/strict')
const {chromium}=require('playwright')
const {readFileSync:read}=require('node:fs')
const {pathToFileURL}=require('node:url')
;(async()=>{
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input','--disable-background-networking']})
  try{
    const live=process.argv.includes('--live')
    const ip=Object.values(require('node:os').networkInterfaces()).flat().find(i=>!i.internal&&i.family==='IPv4')?.address
    const url=live?'http://'+ip+':8106/minimidi/virtual-rig/r164/':pathToFileURL('build/Crossing.html').href
    const ctx=await browser.newContext({offline:!live,permissions:[],serviceWorkers:'block'})
    const p=await ctx.newPage()
    p.setDefaultTimeout(5000)
    const errors=[]
    p.on('pageerror',e=>errors.push(String(e)))
    p.on('console',m=>{if(m.type()==='error')console.log(m.text().slice(0,200))})
    await ctx.route('**/*',r=>{
      if(r.request().url()===url)return r.continue()
      if(live&&r.request().url()===new URL('/minimidi',url).href)return r.fulfill({body:'Labs'})
      errors.push(r.request().url());return r.abort()
    })
    await p.addInitScript(()=>{
      window.contexts=[]
      const native=AudioNode.prototype.connect
      AudioNode.prototype.connect=function(node,...args){
        if(node===this.context.destination)return native.call(this,this.context.createAnalyser())
        return native.call(this,node,...args)
      }
      window.AudioContext=class extends AudioContext{
        constructor(o){super({...o,sinkId:{type:'none'}});contexts.push(this)}
      }
    })
    await p.goto(url)
    await p.waitForSelector('#stop:disabled')
    await p.waitForSelector('#play:enabled')
    assert.match(await p.textContent('#status'),/6 checks passed · 59/)
    assert.equal(await p.evaluate(()=>contexts.length),0)
    for(const k of [4,5,8,9,32,1]){
      await p.getByText('→ '+k,{exact:true}).click()
      assert.equal(await p.textContent('#long .on'),String(k))
      assert.equal(await p.textContent('#short .on'),String(k))
      assert.equal(await p.textContent('#range'),(4*Math.floor((k-1)/4)+1)+'–'+(4*Math.ceil(k/4)))
    }
    await p.getByText('→ 5',{exact:true}).click()
    await p.screenshot({path:'build/page.png',fullPage:true})
    await p.click('#play')
    await p.waitForTimeout(100)
    assert.equal(await p.evaluate(()=>contexts.length),0)
    await p.click('#stop')
    await p.click('[data-sound]')
    await p.click('#parts button:nth-child(5)')
    await p.waitForFunction(()=>contexts.at(-1)?.state==='running')
    await p.click('[data-sound]')
    await p.waitForFunction(()=>contexts.at(-1)?.state==='closed')
    assert(await p.isDisabled('#stop'))
    await p.selectOption('#chunk','127')
    await p.click('#run')
    assert.match(await p.textContent('#checks'),/127/)
    for(const [id,file] of [['save','reference/Crossing.mmp'],['after','build/After.mmp'],['wav','build/take.pcm']]){
      const done=p.waitForEvent('download')
      await p.click('#'+id)
      const bytes=read(await (await done).path())
      assert(bytes.subarray(id==='wav'?44:0).equals(read(file)))
    }
    await p.setViewportSize({width:375,height:800})
    assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
    if(live){
      await p.focus('.brand')
      await p.keyboard.press('Enter')
      await p.waitForURL(new URL('/minimidi',url).href)
    }
    assert.deepEqual(errors,[])
    console.log('Muted Chromium',browser.version(),live?'8106':'offline','real WASM, APC lamps 4/5/8/9/32/1, opt in and mute, mobile, byte-exact downloads')
  }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
