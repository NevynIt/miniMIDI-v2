// Isolated document test. The delivered page contains only the board controls.
const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const fs=require('node:fs')
const path=require('node:path')
const fragment=fs.readFileSync(path.join(__dirname,'page.html'),'utf8')
const status={routes:[1,2,4,4,4,4,2,1,8,1],audio:[1,2,3,3,3,3],fx:[0,0,0],engine:[1,1,1,0],
  seq:[1,0,120,0,0,0,0,0,0,0,0,0,0,0,0],duet:[0,0,1,0,0,0]}
async function check(browser){
 const p=await browser.newPage({viewport:{width:1170,height:940}})
 const failures=[]
 p.on('pageerror',err=>failures.push(err.message))
 p.on('request',req=>failures.push(req.url()))
 p.setDefaultTimeout(2500)
 await p.setContent(`<!doctype html><meta charset="utf-8"><style>body{background:#f3f2ea;margin:16px}</style>
 <script>
 window.calls=[];window.errors=[]
 window.Ensemble={
  status:null,onPage:f=>window.changePage=f,onStatus:f=>window.push=f,report:e=>errors.push(e),
  async send(line){calls.push(line);if(window.fail)throw Error('Rejected');return 'OK'}
 }
 </script><div id="patchbay">${fragment}</div>`)
 const sync=s=>p.evaluate(s=>push(s),s)
 const calls=()=>p.evaluate(()=>calls.splice(0))
 const button=name=>p.locator('[data-pb="'+name+'"]')
 const pad=(kind,i)=>button(kind).locator('.pb-cell').nth(i)
 const isOn=el=>el.getAttribute('aria-pressed').then(x=>x==='true')
 assert.equal(await p.locator('button:enabled').count(),0)
 await sync(status)
 assert.deepEqual(await calls(),[])
 assert.equal(await p.locator('.pb-cell').count(),62)
 assert.equal(await p.locator('.pb-cell[aria-pressed=true]').count(),20)
 for(const width of [350,375,720,851,1150]){
  await p.setViewportSize({width,height:900})
  assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 }
 await p.screenshot({path:'build/ensemble.png',fullPage:true})
 await pad('midi',1).click()
 await pad('midi',3).click()
 await pad('audio',11).click()
 assert.deepEqual(await calls(),['wire 0 3','wire 0 11','audio 5 1'])
 assert.equal(await isOn(pad('midi',1)),false)
 await sync({...status,routes:[11,...status.routes.slice(1)],audio:[1,2,3,3,3,1]})
 assert(await isOn(pad('midi',1)))
 assert.equal(await p.locator('[data-wait]').count(),0)
 await button('harm').click()
 await sync({...status,seq:status.seq.map((n,i)=>i===9?1:n)})
 await button('minor').click();await button('major').click();await button('normal').click()
 assert.deepEqual(await calls(),['harmony 1','minor 127','minor 0','normal'])
 await sync(status)
 await button('play').click()
 await button('scenes').locator('button').nth(1).click()
 assert.deepEqual(await calls(),['start','audio 2 1','audio 3 1','audio 5 2','fx 1 84 1'])
 const echo={...status,audio:[1,2,1,1,3,2],fx:[1,84,1]}
 await sync(echo)
 await button('swap').click()
 assert.deepEqual(await calls(),['audio 0 2','audio 1 1','audio 2 2','audio 3 2','audio 5 1'])
 await button('modes').locator('button').nth(2).click()
 await button('send').fill('96')
 await p.waitForTimeout(140)
 await button('include').click()
 assert.deepEqual(await calls(),['fx 2 84 1','fx 2 96 1','fx 2 96 0'])
 const note=button('notes').locator('button').nth(4)
 await note.click()
 await p.waitForTimeout(215)
 assert.deepEqual(await calls(),['key 2 48 96','key 2 48 0'])
 await note.hover();await p.mouse.down()
 await p.evaluate(()=>changePage('synth'));await p.mouse.up()
 assert.deepEqual(await calls(),['key 2 48 96','key 2 48 0'])
 await sync({...status,audio:undefined})
 assert(await pad('audio',0).isDisabled())
 await p.evaluate(()=>window.fail=true)
 await pad('midi',49).click()
 assert.deepEqual(await calls(),['wire 9 17'])
 assert.deepEqual(await p.evaluate(()=>errors),['Rejected'])
 assert(!await isOn(pad('midi',49)))
 await sync(null)
 assert.equal(await p.locator('button:enabled').count(),0)
 assert.deepEqual(failures,[])
 console.log('PASS Ensemble · 62 pads, queued taps, 350–1150 px, readback, keys, FX, presets, rejection, disconnect')
}
;(async()=>{const b=await chromium.launch({args:['--disable-audio-output','--no-sandbox']})
try{fs.mkdirSync('build',{recursive:true});await check(b)}finally{await b.close()}})().catch(e=>{console.error(e);process.exitCode=1})
