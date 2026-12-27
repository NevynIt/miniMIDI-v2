const {chromium}=require('playwright')
const fs=require('fs'),assert=require('assert/strict'),{execFileSync}=require('child_process')
const proof=JSON.parse(fs.readFileSync('proof.json'))
const dir=fs.mkdtempSync('/tmp/proof-')
const url=process.argv[2]||'http://127.0.0.1:18191/'
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-input','--disable-audio-output']})
 try{
  const p=await b.newPage()
  p.setDefaultTimeout(4500)
  p.on('pageerror',e=>console.error(e.message))
  p.on('console',m=>{if(m.type()==='error')console.error(m.text())})
  await p.addInitScript(()=>{
    window.AudioContext=class extends AudioContext{
      constructor(opts){super({...opts,sinkId:{type:'none'}})}
    }
    const connect=AudioNode.prototype.connect
    AudioNode.prototype.connect=function(node,...args){
      if(node===this.context.destination)return node
      return connect.call(this,node,...args)
    }
    window.fake={name:'Simulated'}
    navigator.requestMIDIAccess=async()=>({inputs:new Map([[0,fake]])})
  })
  const requests=[]
  p.on('request',req=>requests.push(req.url()))
  await p.goto(url.endsWith('virtual-rig/')?url+'r191/':url)
  await p.waitForSelector('#grid button')
  assert.equal(await p.getAttribute('header a','href'),'/minimidi')
  assert.equal(await p.textContent('[data-sound]'),'Enable sound')
  await p.click('[data-sound]')
  async function render(id){
    await p.click(id)
    await p.waitForSelector('#stats[data-hash]:not([data-hash=""])')
    const result=await p.$eval('#stats',e=>({...e.dataset}))
    assert(+result.peak>0)
    return result
  }
  console.log('Glass stairs',await render('#play'))
  await p.click('[data-sound]')
  assert.equal(await p.locator('.active').count(),0)
  await p.click('#midi')
  await p.selectOption('#port',{index:1})
  await p.evaluate(()=>fake.onmidimessage({data:[144,64,100]}))
  assert.match(await p.textContent('#stats'),/^1 notes/)
  await p.click('#stop')
  assert(await p.evaluate(()=>!fake.onmidimessage))
  const initial=requests.length
  for(const kind of ['Tracks','Rhythm']){
    const src='/tmp/minimidi-circuit/'+kind+'.zip'
    await p.setInputFiles('#file',src)
    await p.waitForSelector('#save:enabled')
    for(const row of Object.values(proof).filter(r=>r.path.startsWith(kind+'/'))){
      await p.selectOption('#choice',row.path)
      await p.locator('#info').filter({hasText:row.result}).waitFor()
      if(row.path.endsWith('.ncs')){
        const before=await render('#play'),after=await render('#edit')
        assert.notEqual(before.hash,after.hash)
        console.log(row.path,before,after)
      }
      const download=p.waitForEvent('download')
      await p.click('#save')
      const d=await download
      assert.equal(d.suggestedFilename(),'Circuit-copy.zip')
      await d.saveAs(dir+'/copy.zip')
      const diff=execFileSync('python3',['-B','rig.py','diff',src,dir+'/copy.zip'],{encoding:'utf8'}).trim().split('\n').map(JSON.parse)
      assert.equal(diff.length,2)
      assert.equal(diff[0].result,row.result)
      assert.equal(diff[1].offset,row.offset)
      console.log('Verified',row.path,row.offset)
    }
  }
  execFileSync('python3',['-c',`import zipfile
open("${dir}/session.ncs","wb").write(zipfile.ZipFile('/tmp/minimidi-circuit/Tracks.zip').read("${Object.values(proof)[0].path}"))`])
  await p.setInputFiles('#file',dir+'/session.ncs')
  await p.locator('#save').filter({hasText:'Save edited file only'}).waitFor()
  await render('#play')
  await p.setInputFiles('#file',{name:'short.ncs',mimeType:'application/octet-stream',buffer:Buffer.from('USER')})
  await p.waitForSelector('#save:disabled')
  await p.locator('#status').filter({hasText:'Unfamiliar'}).waitFor()
  assert(await p.isDisabled('#play'))
  execFileSync('python3',['-B','rig.py','fixture',dir+'/folder'])
  await p.setInputFiles('#folder',dir+'/folder')
  await p.waitForSelector('#play:enabled')
  assert(await p.isDisabled('#save'))
  await render('#play')
  assert.deepEqual(requests.slice(initial),[])
  console.log('Mute, mock input, Stop, malformed input, synthetic folder, no uploads PASS')
 }finally{await b.close();fs.rmSync(dir,{recursive:true,force:true})}
})().catch(e=>{console.error(e);process.exitCode=1})
