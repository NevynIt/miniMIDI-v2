const assert = require('node:assert/strict')
const {chromium} = require('playwright')
const {readFileSync, existsSync} = require('node:fs')
const {pathToFileURL} = require('node:url')
const dir = '../build/r89/', file = dir+'Patch-views.html', prefix = '/minimidi/virtual-rig/'
const errors = []

function guard() {
  assert.ok(!existsSync('/tmp/minimidi-watch-20261219/STOP'),'STOP')
}

// Synchronous run in the actual page between browser paints. Click the real
// controls on the live instance and use a second stationary WASM as reference.
// Do not intercept or replace any of the engine's functions.
function compare() {
  const x = window.unit.instance.exports
  const y = new WebAssembly.Instance(window.unit.module).exports
  y._initialize()
  y.boot()
  const check = (v,reason) => {if(!v) throw Error(reason)}
  const words = (e,ptr,n) => new Uint32Array(e.memory.buffer, ptr, n)
  const state = e => words(e,e.snapshot(),98)
  const click = selector => document.querySelector(selector).click()
  const path = ['right=1','left=1','view=matrix','view=bundles','layer=midi','view=banks',
    'left=1','right=1','view=matrix','view=bundles','layer=audio','view=banks','left=0','right=0',
    'from="5"','layer=midi','left=0','right=0','from="1"','layer=audio']
  const lanes = [5,6,8,9,11,12,14,15,17,18,20,21,22,23,24,25]
  let moves=0, checks=0, withUnison=0
  click('#reset')
  for (let f=0; f<192000; f+=32) {
    if (f===69632) click('#join')
    else if (f===182400) { click('#gate'); y.gate(0) }
    else if (f) check(!x.advance(32),'advance')
    check(!y.advance(32),'reference')
    if (f%4096===0 || [69600,69632,69664,70720,71680].includes(f)) {
      const selector=path[moves++%path.length].replace(/=([01])$/,'="$1"')
      click('[data-'+selector+']')
      if (f>=69120 && f<70720) ++withUnison
    }
    const a=state(x), b=state(y)
    for (let i=0;i<98;++i) {
      let want=b[i]
      if (f>=69632) {
        if (i===2 || i===15 || (i>=61 && i<=63)) ++want
        if (i===3) want |= 7<<19
      }
      check(a[i]===want,'state '+i+' at '+f)
    }
    const log=words(y,y.receipts(),8*b[12])
    check(words(x,x.receipts(),8*a[12]).every((v,i)=>log[i]===v),'delivery')
    for (const id of lanes) {
      const ref=words(y,y.pcm(id),32)
      check(words(x,x.pcm(id),32).every((v,i)=>v===ref[i]),'PCM '+id+' frame '+f)
      checks+=32
    }
  }
  check(+document.querySelector('#moves').textContent===moves,'lost click')
  check(+document.querySelector('#diff').textContent===0,'navigation side effect')
  const deliveries=state(x)[8]
  click('#reset')
  return {moves,withUnison,checks,deliveries}
}

async function test(browser,origin='') {
  const local=pathToFileURL(file).href, url=origin?origin+prefix+'r89/':local
  const ctx=await browser.newContext({offline:!origin,permissions:[],serviceWorkers:'block',
    viewport:{width:1366,height:970},acceptDownloads:true})
  const p=await ctx.newPage()
  p.setDefaultTimeout(5000)
  p.on('pageerror',e=>errors.push(e.message))
  p.on('console',m=>{ if(m.type()==='error') errors.push(m.text()) })
  await p.exposeFunction('unexpectedMedia',name=>errors.push('Blocked '+name))
  await p.addInitScript(()=>{
    function blocked(name) {
      return function(){ window.unexpectedMedia(name); throw new Error('Forbidden '+name) }
    }
    for (const key of ['Audio','AudioContext','webkitAudioContext','OfflineAudioContext','RTCPeerConnection','WebSocket'])
      Object.defineProperty(window,key,{value:blocked(key)})
    for (const key of ['mediaDevices','requestMIDIAccess','usb','serial','hid','bluetooth'])
      Object.defineProperty(navigator,key,{get:blocked(key)})
    HTMLMediaElement.prototype.play=blocked('playback')
    const instantiate=WebAssembly.instantiate
    WebAssembly.instantiate=async(...args)=>{
      const result=await instantiate(...args)
      if (result.instance?.exports?.jacks) window.unit=result
      return result
    }
  })
  await p.route('**/*',r=>{
    const u=r.request().url()
    if (u===local || u.startsWith('blob:')) return r.continue()
    if (origin && u===origin+'/minimidi') return r.fulfill({body:'Labs index fixture',contentType:'text/plain'})
    if (origin && new URL(u).origin===origin) return r.continue()
    errors.push('Unexpected request '+u)
    return r.abort()
  })
  const content=sel=>p.textContent(sel)
  const layout=async width=>{
    await p.setViewportSize({width,height:970})
    assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'overflow '+width)
  }
  if (origin) {
    for (const slug of ['/r89/','/r89/index.html',prefix+'r89/',prefix+'r89']) {
      const response=await fetch(origin+slug)
      assert.equal(response.status,200)
      assert.equal(await response.text(),readFileSync(file,'utf8'))
      assert.match(response.headers.get('permissions-policy'),/microphone=\(\).*midi=\(\)/)
    }
    for (const path of ['rig.cpp','results/report.json','rig.wasm','browser.cjs','inputs.py'])
      assert.equal((await fetch(url+path)).status,404)
    for (const path of ['', 'patchbay.html']) {
      await p.goto(origin+prefix+path)
      await p.waitForSelector('.patchViewsLink')
      assert.equal(await p.locator('.patchViewsLink').evaluate(a=>a.href),url)
      await layout(360)
      await layout(1366)
    }
  }
  guard()
  await p.goto(url)
  await p.waitForSelector('#desk')
  await p.evaluate(()=>document.fonts.ready)
  const snapshot=()=>p.evaluate(()=>{
    const x=window.unit.instance.exports
    return [...new Uint32Array(x.memory.buffer,x.snapshot(),98)]
  })
  const click=selector=>p.click(selector)
  const route=async (a,b,mask)=>{
    const sel='[data-patch="'+a+'-'+b+'"]'
    assert.equal(await p.getAttribute(sel,'data-mask'),String(mask))
    return sel
  }
  const action=async (a,b,mask)=>click(await route(a,b,mask))
  assert.equal(await content('#count'),'5 / 6')
  assert.equal(await content('#cables'),'17')
  assert.match(await content('#slot0 .notes'),/C3/)
  const waitUntil=async predicate=>{
    for (let n=0;n<75;++n) {
      if (predicate(await snapshot())) return
      await p.waitForTimeout(50)
    }
    assert.fail('Renderer did not reach expected frame')
  }
  await waitUntil(s=>s[0]>12000)
  await p.screenshot({path:dir+(origin?'hosted':'desktop')+'.png'})
  const result=await p.evaluate(compare)
  assert.deepEqual(result,{moves:51,withUnison:3,checks:3072000,deliveries:114})
  console.log('Browser reference',result)
  const initial=await snapshot()
  await click('[data-left="1"]')
  await click('[data-right="1"]')
  assert.ok(await p.isDisabled('[data-from="20"]'))
  await click('[data-layer=midi]')
  await click('[data-right="1"]')
  assert.ok(await p.isDisabled('[data-to="19"]'))
  await click('#join')
  assert.equal(await content('#count'),'6 / 6')
  assert.ok(await p.isEnabled('[data-to="19"]'))
  assert.ok(await p.isDisabled('#join'))
  const joined=await snapshot()
  assert.equal(joined[2],2)
  assert.deepEqual(joined.slice(16,42),initial.slice(16,42))
  assert.ok(joined[0]>initial[0] && (joined[68]&1))
  assert.equal(await content('#slot5 .notes'),'Unpatched')
  await click('[data-layer=audio]')
  assert.ok(await p.isEnabled('[data-from="20"]'))
  assert.equal(await p.getAttribute('[data-right="1"]','aria-pressed'),'true')
  await click('[data-view=matrix]')
  assert.equal(await p.locator('.cell').count(),48)
  await action(6,23,1)
  await route(6,23,0)
  await click('[data-view=bundles]')
  const half=await route(5,22,1)
  assert.equal(await p.getAttribute(half,'aria-pressed'),'mixed')
  await route(8,24,1)
  assert.equal(await content('#cables'),'16')
  await layout(390)
  await p.screenshot({path:dir+'phone.png'})
  await layout(320)
  await click('[data-view=banks]')
  await click('[data-left="0"]')
  await click('[data-right="0"]')
  assert.equal(await p.locator('[data-edge="6-23"]').count(),0)
  assert.equal(await p.getAttribute('[data-to="23"]','aria-pressed'),'false')
  await click('[data-view=bundles]')
  await click(half)
  await route(5,22,3)
  await click('[data-view=banks]')
  assert.equal(await p.locator('[data-edge="6-23"]').count(),1)
  await click('[data-to="23"]')
  await click('[data-to="23"]')
  assert.equal(await content('#cables'),'17')
  await layout(1366)
  await click('[data-layer=midi]')
  await click('[data-view=matrix]')
  await action(3,19,0)
  await click('[data-view=bundles]')
  await route(2,19,2)
  await click('[data-layer=audio]')
  await action(20,22,0)
  await route(20,22,3)
  assert.equal(await content('#cables'),'20')
  await waitUntil(s=>s[97]>0)
  assert.equal(await content('#diff'),'0')
  await click('[data-layer=midi]')
  await click('[data-view=matrix]')
  await action(0,4,1)
  assert.match(await content('#message'),/Panic/)
  await click('#gate')
  assert.equal((await snapshot())[68]&1,1)
  await click('#panic')
  const silenced=await snapshot()
  assert.ok(silenced[9] && !silenced.slice(68,92).some(Boolean))
  assert.ok(await p.evaluate(()=>{ const x=window.unit.instance.exports
    return [22,23,24,25].every(id=>!new Int32Array(x.memory.buffer,x.pcm(id),32).some(Boolean)) }))
  await click('#panic')
  assert.equal((await snapshot())[9],0)
  await click('#reset')
  assert.equal(await content('#count'),'5 / 6')
  await click('#checks summary')
  const download=p.waitForEvent('download')
  await click('#save')
  assert.deepEqual(JSON.parse(readFileSync(await (await download).path())),JSON.parse(readFileSync('results/report.json')))
  assert.equal(await p.getAttribute('.brand','href'),'/minimidi')
  if (origin) {
    for (const input of ['mouse','keyboard']) {
      if (input==='mouse') await click('.brand svg')
      else await p.press('.brand','Enter')
      await p.waitForURL(origin+'/minimidi')
      await p.goto(url)
      await p.waitForSelector('#desk')
    }
  }
  await ctx.close()
  assert.deepEqual(errors,[])
  console.log(origin||'Offline file','passed. Banks, matrix, pairs, join, edit, Nova, Panic, reset, export, layout, links.')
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
