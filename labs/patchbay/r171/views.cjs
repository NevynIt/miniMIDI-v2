const {chromium}=require('playwright'),fs=require('fs'),assert=require('node:assert/strict')
const uri=p=>require('url').pathToFileURL(p).href
async function review(){
  const errors=[]
  const b=await chromium.launch({args:['--disable-audio-output','--mute-audio','--disable-background-networking']})
  try{
    const p=await b.newPage({permissions:[],offline:true})
    p.on('pageerror',e=>errors.push(String(e)))
    await p.addInitScript(()=>{
      window.AudioContext=class extends AudioContext {constructor(o){super({...o,sinkId:{type:'none'}})}}
      for(const k of ['requestMIDIAccess','usb','serial','hid','bluetooth'])Object.defineProperty(navigator,k,{value:undefined})
      if(navigator.mediaDevices){
        navigator.mediaDevices.enumerateDevices=async()=>[]
        navigator.mediaDevices.getUserMedia=()=>{throw Error('capture blocked')}
      }
    })
    await p.addInitScript(()=>{
      window.Crossing={snapshot:()=>JSON.stringify(window.snap),act:()=>{}}
      window.snap=[Array(320).fill(0),'',0,0,'','',false]
    })
    await p.goto(uri('R170/assets/index.html'))
    await p.click('nav button:nth-child(2)',{timeout:3000})
    const snapshots=fs.readFileSync('snapshots.jsonl','utf8').trim().split('\n').map(s=>JSON.parse(s))
    const steps=[4,5,8,9,32,1,24,3]
    assert.equal(snapshots.length,8)
    for (const [i,snap] of snapshots.entries()){
      const n=steps[i]
      const [lit,first,size,total,caption]=await p.evaluate(s=>{
        window.snap=s;paint()
        return [Number(document.querySelector('#steps .on').textContent),Number(document.querySelector('#steps .window').textContent),
          document.querySelectorAll('#steps .window').length,document.querySelectorAll('#steps button').length,document.querySelector('#position').textContent]
      },snap)
      assert.deepEqual([lit,first,size,total],[n,1+4*Math.floor((n-1)/4),4,32])
      assert(caption.includes('Beat '+Math.ceil(n/4)),caption)
    }
    console.log("APK view via host JNI snapshots, current step, four-row window, beat, 32 cells",steps.join(" "))
    await p.goto(uri('R168/artifacts/miniMIDI-Studio.html')+'#crossing')
    await p.waitForFunction(()=>document.querySelector('#x-budget').innerText.includes('6 inputs'),null,{timeout:5000})
    await p.click('#x-play')
    const seen=await p.evaluate(async()=>{
      const seen=[]
      for(let i=0;i<220;i++){
        const cells=[...document.querySelectorAll('#x-head button')]
        const step=cells.findIndex(c=>c.getAttribute('aria-current')==='true')
        const active=cells.filter(c=>c.dataset.window==='true')
        if(cells.length!==32||active.length!==4||cells.indexOf(active[0])!==4*Math.floor(step/4))throw Error('page at '+step)
        if(seen.at(-1)!==step+1)seen.push(step+1)
        if(step>=8)break
        await new Promise(resolve=>setTimeout(resolve,16))
      }
      return seen
    })
    for(const n of [4,5,8,9])assert(seen.includes(n),String(seen))
    console.log('Studio HTML running, 32 cells, lit step and group of four',seen.join(' '))
    assert.deepEqual(errors,[])
  }finally{await b.close()}
}
review().catch(e=>{console.error(e);process.exitCode=1})
