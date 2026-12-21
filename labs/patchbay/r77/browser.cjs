const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const fs=require('node:fs')
const path=require('node:path')
const {pathToFileURL}=require('node:url')
const {createHash}=require('node:crypto')
const out=path.resolve(__dirname,'../build-r77')
const file=path.join(out,'Release.html')
const base=process.env.R77_URL
const csv=name=>{
  const [header,...lines]=fs.readFileSync(path.join(__dirname,'results',name+'.csv'),'utf8').trim().split('\n')
  const keys=header.split(',')
  return lines.map(line=>Object.fromEntries(line.split(',').map((field,i)=>[keys[i],field])))
}
const golden=csv('summary')
const recipe=fs.readFileSync(path.join(__dirname,'replay.json'))
async function test(browser){
  const ctx=await browser.newContext({viewport:{width:1366,height:900},acceptDownloads:true})
  const page=await ctx.newPage()
  const errors=[]
  page.setDefaultTimeout(5000)
  page.on('pageerror',e=>{errors.push(e.message);console.error(e.message)})
  page.on('requestfailed',r=>errors.push(r.url()))
  await page.addInitScript(()=>{
    window.AudioContext=class extends window.AudioContext{
      constructor(options){
        super({...options,sinkId:{type:'none'}})
        if(this.sinkId?.type!=='none') throw Error('A silent test sink is required')
        window.silent=true
      }
    }
  })
  const click=id=>page.locator('#'+id).click()
  const read=id=>page.locator('#'+id).textContent()
  const pressed=async(id,value)=>assert.equal(await page.locator('#'+id).getAttribute('aria-pressed'),String(value),id)
  const shot=name=>page.screenshot({path:path.join(out,name+'.png'),fullPage:true,animations:'disabled'})
  const size=async width=>{
    await page.setViewportSize({width,height:860})
    await page.evaluate(()=>document.fonts.ready)
    const overflow=await page.evaluate(()=>document.documentElement.scrollWidth-window.innerWidth)
    assert.equal(overflow,0,'Overflow at '+width)
    assert.ok((await page.locator('#scene').boundingBox()).width>=145)
  }
  const download=async id=>{
    await new Promise(resolve=>setTimeout(resolve,135))
    const [download]=await Promise.all([page.waitForEvent('download'),click(id)])
    return fs.readFileSync(await download.path())
  }
  if(base){
    await page.route(new URL('/minimidi',base).href,route=>route.fulfill({body:'Labs',contentType:'text/html'}))
    for(const url of [base,base+'r77/']) for (const method of ['click','keyboard']){
      assert.ok((await page.goto(url)).ok())
      const logo=page.getByRole('link',{name:'miniMIDI Labs'})
      assert.equal(await logo.getAttribute('href'),'/minimidi')
      assert.equal(await logo.locator('span').textContent(),'miniMIDI')
      if(method==='click')await logo.locator('svg').click()
      else await logo.press('Enter')
      await page.waitForURL(new URL('/minimidi',base).href)
    }
    await page.goto(base)
    await page.waitForFunction(()=>document.querySelector('#status').textContent==='WASM ready')
    await click('audio')
    await click('midi')
    for(const width of [320,390,490,725,1366]) await size(width)
    await shot('home')
    await click('release')
    await page.waitForURL(base+'r77/')
    assert.deepEqual(await download('offline'),fs.readFileSync(file))
    console.log('Served editor, links and standalone download passed')
  }else{
    await ctx.setOffline(true)
    await page.goto(pathToFileURL(file).href)
    assert.equal(await page.locator('#offline').count(),0)
  }
  await page.waitForFunction(()=>document.getElementById('stamp')?.textContent.includes('Slot'))
  assert.match(await read('stamp'),/2253.*72096/)
  assert.equal(await read('oldNotes'),'C4')
  assert.equal(await read('newNotes'),'Keys clear')
  assert.match(await read('after'),/5.33 ms/)
  assert.equal(await page.evaluate(()=>!!window.silent),false)
  for(const w of [1366,725,720,430,390,360,320]){
    await size(w)
    if([1366,725,390,320].includes(w)) await shot('start-'+w)
  }
  await size(1366)
  await click('prev')
  assert.match(await read('stamp'),/2245.*71840/)
  assert.match(await read('waiting'),/1 waiting/)
  await click('next')
  await page.locator('#seek').press('End')
  assert.equal(await read('oldNotes'),'C4')
  assert.equal(await read('newNotes'),'Keys clear')
  await page.locator('#events summary').click()
  await page.locator('#rows button').getByText('2253').click()
  await shot('log')
  assert.match(await page.locator('#rows tr[data-active=true]').textContent(),/#3 release.*#4 pedal.*\+8/)
  await page.locator('#events summary').click()
  await page.evaluate(()=>window.scrollTo(0,0))
  await page.keyboard.press('a')
  await pressed('a',true)
  await pressed('sound',false)
  assert.equal(await page.evaluate(()=>!!window.silent),false)
  await click('sound')
  await pressed('sound',true)
  assert.equal(await page.evaluate(()=>window.silent),true)
  await page.keyboard.press('b')
  await pressed('a',false)
  await pressed('b',true)
  await click('sound')
  await pressed('sound',false)
  await click('sound')
  await pressed('sound',true)
  await page.keyboard.press('Escape')
  await pressed('panic',true)
  assert.ok(await page.locator('#play').isDisabled())
  await shot('panic')
  await click('panic')
  await pressed('a',false)
  await pressed('b',false)
  await click('play')
  await pressed('a',true)
  await click('play')
  await pressed('a',false)
  for(let n=0;n<=28;n++){
    await page.locator('#delay').fill(String(n))
    if(n===13) assert.match(await read('after'),/5.33 ms/)
    await page.locator('#seek').press('End')
    assert.equal(await read('oldNotes'),n<=5?'Keys clear':'C4','A at delay '+n)
    assert.equal(await read('newNotes'),n<=21?'Keys clear':'C4','B at delay '+n)
  }
  await click('drop')
  assert.match(await read('event'),/timed out/)
  await click('reset')
  assert.equal(await read('ms'),'8.67 ms')
  console.log('Both takes, controls and 29 delays passed')
  await page.locator('#events summary').click()
  assert.deepEqual(await download('recipe'),recipe)
  const trace=(await download('csv')).toString()
  assert.match(trace,/2253,72096,PC 2,TDM #3 C4 off,duplicate,release,P2 #3 release → P2 #4 pedal \(\+8\)/)
  for(const row of golden){
    const id=row.case
    await page.selectOption('#scene',id)
    const expected=csv('events').filter(e=>e.case===id)
    const rows=await page.locator('#rows tr').evaluateAll(rs=>rs.map(r=>[...r.cells].map(c=>c.textContent)))
    assert.deepEqual(rows.filter(r=>r[3]!=='Deadline').map(r=>[r[0],r[4],r[5]]),
      expected.map(e=>[e.slot,e.before,e.after]),id)
    for(const [which,hash] of [['wavA',row.oldKeysSHA256],['wavB',row.keysSHA256]]){
      const wav=await download(which)
      assert.equal(wav.length,480044)
      assert.equal(wav.readUInt32LE(24),48000)
      assert.equal(wav.readUInt16LE(22),1)
      assert.equal(createHash('sha256').update(wav.subarray(44)).digest('hex'),hash,id+' '+which)
    }
    if(id==='forward' || id==='reverse'){
      await page.locator('#rows tr').filter({hasText:'G4 on'}).locator('button').first().click()
      assert.match(await read('after'),/G4 plays immediately/)
      await shot(id)
      await click('b')
      await pressed('b',true)
      await click('b')
    }
  }
  console.log('17 traces and 34 exact WAVs matched')
  await page.locator('#events summary').click()
  await page.evaluate(()=>window.scrollTo(0,0))
  await click('reset')
  await click('play')
  await page.waitForFunction(()=>document.getElementById('b').getAttribute('aria-pressed')==='true',null,{timeout:7500})
  await shot('playing')
  await page.waitForFunction(()=>document.getElementById('hint').textContent.includes('End of phrase'),null,{timeout:7500})
  assert.deepEqual(errors,[])
  console.log('Sequential play finished and browser stayed silent')
  await ctx.close()
}
;(async()=>{
  const browser=await chromium.launch({headless:true,args:['--mute-audio']})
  try{await test(browser)}finally{await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1})
