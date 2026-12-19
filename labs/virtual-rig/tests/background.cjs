// Exercise native Chromium tab visibility. No focus or timer overrides.
const assert = require('node:assert/strict')
const fs = require('node:fs')
const os = require('node:os')
const path = require('node:path')
const { once } = require('node:events')
const sleep = require('node:timers/promises').setTimeout
const { launch, open } = require('./timing.cjs')
const base = 'http://127.0.0.1:8106/'

async function page(call, name) {
  const tab = await open(call,name+'.html',base)
  for (let n=0;n<40;n++) {
    await sleep(100)
    if (await tab.run("document.querySelector('#listen')?.disabled === false")) return tab
  }
  throw Error('Could not open '+name)
}
async function run(call) {
  const mixer = await page(call,'mixer')
  await mixer.run(`window.AudioContext = class extends AudioContext {
    constructor(opts){ super({...opts, sinkId:{type:'none'}}); window.ac = this }
  };document.querySelector('#listen').click()`,true)
  const score = await page(call,'sequencer')
  const bay = await page(call,'patchbay')
  await bay.show()
  await sleep(300)
  const hidden = await Promise.all([mixer,score,bay].map(tab=>tab.run('document.hidden')))
  assert.deepEqual(hidden,[true,true,false])
  await bay.run(`window.events = 0; window.audible = 0;
    new MutationObserver(()=>events++).observe(document.querySelector('#trace'),{childList:true});
    const left=document.querySelector('[data-meter="7"]')
    new MutationObserver(()=>{ if (+left.style.getPropertyValue('--peak')>0) audible++ }).observe(left,{attributes:true});
    document.querySelector('[data-transport="play"]').click()`,true)
  const at = await mixer.run('ac.currentTime')
  await sleep(5100)
  const audioSeconds = await mixer.run('ac.currentTime')-at
  const frames = await score.run('S.time[0]')
  const output = await bay.run('[events,audible]')
  assert.deepEqual(await Promise.all([mixer,score,bay].map(tab=>tab.run('document.hidden'))),hidden)
  assert(audioSeconds>4 && frames>4*48000)
  assert(output[0]>50 && output[1]>40)
  await bay.run("document.querySelector('#allOff').click()",true)
  await sleep(300)
  assert(await bay.run(`[...document.querySelectorAll('[data-meter]')].every(el=>+el.style.getPropertyValue('--peak')===0)`))
  const result = {browser:(await call('Browser.getVersion')).product, hiddenMixerScoreBay:hidden,
    audioSeconds, scoreFrames:frames, traceUpdates:output[0], leftPeakUpdates:output[1], panicSilent:true}
  fs.writeFileSync('build/background.json',JSON.stringify(result,null,2)+'\n')
  console.log(result)
}

async function main() {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(),'virtual-rig-'))
  const { child, call } = launch(dir)
  try {
    await run(call)
  } finally {
    const stopped = once(child,'close')
    if (child.exitCode===null) await call('Browser.close').catch(()=>child.kill())
    await stopped
    fs.rmSync(dir,{recursive:true,force:true})
  }
}
main().catch(e=>{console.error(e);process.exitCode=1})
