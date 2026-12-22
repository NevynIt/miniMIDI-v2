const $=id=>document.getElementById(id)
const group=name=>[...document.querySelectorAll('[data-'+name+']')]
const light=(name,index)=>group(name).forEach((el,i)=>el.setAttribute('aria-pressed',String(i===index)))
const number=x=>x.toLocaleString('en-US')
const rate=48000, total=768000, stride=584, size=16000*stride
const places=[[0,total],[384000,576000],[660000,total]]
const names=['Bypass','Two echoes','Octave answer','Lose Charlie']
const plots=['#76e3c2','#ffb784','#dfef81']
let api, ram, rows, loaded=-1, take=1, halo=false, skew=0, cue=0, output=3
let left=0, end=total, here=0, playing=false, busy=true, stopped=false
let anchor=0, tick=0, source, request=0
function error(msg){
  $('error').hidden=false
  $('error').textContent=String(msg)
}
function cut(){
  if(!source)return
  source.stop()
  source.disconnect()
  source=null
}
const monitor=createMonitor({start:()=>playFromHere(),stop:cut,error})
const ix=f=>12*f+8*Math.floor(f/48)
const state=f=>rows[Math.floor(f/48)*stride+576]
const previous=f=>f?rows[ix(f-1)+8]:0
const halfway=(a,b)=>Math.trunc((a+b)/2)
function sample(f,p,lane){
  if(!halo)return rows[p+(lane===2&&output===0?3:lane)]
  const l=rows[p+7],r=skew?previous(f):rows[p+8]
  if(lane===0)return l
  if(lane===1)return r
  if(output===1)return skew?halfway(l,r):rows[p+9]
  if(output===3)return skew?rows[p+11]:rows[p+9]-rows[p+3]
  return skew?halfway(l,-r):rows[p+10]
}
function playFromHere(){
  cut()
  if(!playing||busy||stopped||!monitor.enabled||here>=end)return
  const ctx=monitor.context(),buffer=ctx.createBuffer(2,end-here,rate)
  const a=buffer.getChannelData(0),b=buffer.getChannelData(1)
  const stereo=halo?output===0:output===1
  const gain=(halo&&output===3?16:1)/32768
  for(let f=here,i=0;f<end;f++,i++){
    const p=ix(f)
    if(stereo){
      a[i]=sample(f,p,0)*gain
      b[i]=sample(f,p,1)*gain
    }else{
      const value=halo?sample(f,p,2):rows[p+[3,0,0,2][output]]
      a[i]=b[i]=value*gain
    }
  }
  source=ctx.createBufferSource()
  source.buffer=buffer
  source.connect(monitor.output)
  source.start()
  anchor=performance.now()-here/48
}
function message(text,warn=false){
  if($('story').textContent!==text)$('story').textContent=text
  $('led').classList.toggle('warn',warn)
}
function readout(){
  if(!rows||busy)return
  const f=Math.min(end-1,here),p=ix(f)
  $('needle').style.left=((f-left)/(end-left)*100)+'%'
  $('time').textContent=(here/rate).toFixed(3)+' s'
  $('seek').value=f
  $('seek').setAttribute('aria-valuetext','Frame '+f+', '+(f/rate).toFixed(3)+' seconds')
  $('frame').textContent='Frame '+number(f)+'  ·  L '+sample(f,p,0)+'   R '+sample(f,p,1)+'   '+$('sign').textContent+' '+sample(f,p,2)
  if(stopped)return message('Panic · Press Play for a fresh start.',true)
  if(playing){
    if(!halo&&state(f))return message('Return rejected · Main keeps playing.',true)
    if(!halo&&take===3&&f>=687984&&f<693984)return message('Fresh approval · Filling the short room.')
    if(!halo&&take>=2&&f>=414048&&f<535071)return message('Bravo joins the first echo an octave up.')
    if(halo&&f>=390000&&f<480000)return message(skew?'Right is one frame late. Halo leaks into mono.':'Halo sits on opposite sides of the stereo pair.',!!skew)
    return message('Bar '+(1+Math.floor(f/96000))+' of 8 · '+(monitor.enabled?'Playing':'Playing silently'))
  }
  if(here>=end)return message('Passage complete · Play to repeat.')
  if(!halo&&state(f))return message('Return rejected · Main survives.',true)
  if(halo)return message(skew?'One frame at 48 kHz is 20.83 µs.':'Try folding the pair to mono.')
  message(['Identical inputs · The solo is silent.','Try Bypass to cancel both sides, or choose Held chord.',
    'Drums and bass drop out for the answer.','Charlie restarts at 14.08 s. Compare Main and Echo solo.'][take])
}
function draw(){
  if(!rows||busy)return
  const canvas=$('wave'),box=canvas.getBoundingClientRect()
  if(!box.width||!box.height)return
  const dpr=Math.min(devicePixelRatio||1,2)
  canvas.width=Math.round(box.width*dpr)
  canvas.height=Math.round(box.height*dpr)
  const w=box.width,h=box.height,c=canvas.getContext('2d')
  c.scale(dpr,dpr)
  const ticks=cue===0?8:4
  $('ruler').replaceChildren()
  for(let j=0;j<ticks;j++){
    const x=j*w/ticks,t=left+j*(end-left)/ticks
    const node=document.createElement('span')
    node.textContent=cue===0?String(j+1):+(t/rate).toFixed(2)+'s'
    if(t>=384000&&t<576000)node.className='em'
    $('ruler').append(node)
    c.fillStyle='#324649'
    c.fillRect(Math.floor(x),0,1,h)
  }
  const pos=f=>Math.round((f-left)*w/(end-left))
  if(cue===0){
    c.fillStyle='#dcff7e09'
    c.fillRect(pos(384000),0,pos(576000)-pos(384000),h)
  }
  if(!halo&&take===3){
    for(const [a,b] of [[414816,414864],[673920,673968],[675840,687984]]){
      const x=pos(a)
      c.fillStyle='#ff866c26'
      c.fillRect(x,0,Math.max(3,pos(b)-x),h)
      c.fillStyle='#ff967a'
      c.fillRect(x,0,2,h)
    }
  }
  const columns=Math.max(1,Math.floor(w))
  for(let lane=0;lane<3;lane++){
    const mid=h*(lane+.5)/3, scale=h*.141/(lane===2&&halo&&output===3?380:lane===2&&(!halo?output!==0:output!==1)?3600:6600)
    c.fillStyle='#405456'
    c.fillRect(0,mid,w,1)
    c.fillStyle=plots[lane]
    for(let i=0;i<columns;i++){
      const lo=left+Math.floor((end-left)*i/columns), hi=left+Math.floor((end-left)*(i+1)/columns)
      let low=0,high=0
      for(let f=lo;f<hi;f++){
        const v=sample(f,ix(f),lane)
        if(v<low)low=v
        if(v>high)high=v
      }
      const top=Math.max(0.52,scale*high), bottom=Math.max(.52,-scale*low)
      c.fillRect(i,mid-top,1.08,top+bottom)
    }
  }
}
function refresh(){
  light('take',take)
  light('shift',skew)
  light('cue',cue)
  light('out',output)
  $('halo').setAttribute('aria-pressed',String(halo))
  $('reed').setAttribute('aria-pressed',String(!halo))
  $('takes').hidden=halo
  $('alignment').hidden=!halo
  group('cue')[2].hidden=halo
  const outputs=halo?['Stereo','Mono','Solo Halo','Leak ×16']:['Main','Stereo',take===3?'Left only':'Dry Reed',take?'Echo solo':'Null']
  group('out').forEach((b,i)=>b.textContent=outputs[i])
  $('subtitle').textContent=halo?'Hide a melody in stereo. Make it vanish in mono.':'Take away the chord and play just its echoes.'
  const main=!halo&&output===0
  const tag=main?'Main':halo?output===1?'Mono':output===3?'Leak':'Halo':take?'Echoes':'Null'
  $('sign').textContent=main?'M':halo&&output===1?'Σ':'Δ'
  $('chL').textContent=halo?'Mix + Halo':'Reed'
  $('chR').textContent=halo?'Mix − Halo':take?'Reed + FX':'Reed'
  $('chS').textContent=tag
  $('formula').textContent=main?'Reed + backing':halo?['(Left − Right) ÷ 2','(Left + Right) ÷ 2','(Left − Right) ÷ 2','Mono − backing'][output]:'Right − Left'
  $('wave').setAttribute('aria-label',[$('chL').textContent,$('chR').textContent,tag].join(', ')+' waveforms from top to bottom')
  let metric=[
    ['Difference peak','0','Reed reaches both sides. Every sample cancels.'],
    ['First reflection','125 ms','A softer reply follows at 250 ms.'],
    ['First octave','8.626 s','Bravo doubles the first reflection in the break.'],
    ['Return muted','255 ms','Two bad blocks and a restart. Main stays intact.']
  ][take]
  if(halo)metric=skew?['Leak peak','345','PCM counts. Listen to the residue at 16× level.']:
    ['Mono error','0','Every sample matches the original backing.']
  ;['what','metric','hint'].forEach((id,i)=>$(id).textContent=metric[i])
  const notes=halo?[
    'An extra voice','Choose Stereo. The same Halo note enters on both sides, with opposite polarity.',
    'Fold it away','Switch to Mono to hear the backing alone. Solo Halo recovers the answer from the difference.',
    'One sample late','Try Right +1 frame and Leak ×16. A thin trace appears where the melody used to cancel.'
  ]:[
    'Find the room','Switch between Dry Reed and Echo solo. The stereo pair puts Reed on the left and Reed with echoes on the right.',
    'Leave a space','Choose Octave answer. The drums drop out in bar five and Bravo follows Reed’s timing, right down to the late F4.',
    'Pull the return','Choose Lose Charlie. The red bands mark rejected returns. Compare Echo solo with the uninterrupted Main.'
  ]
  ;['one','first','two','second','three','third'].forEach((id,i)=>$(id).textContent=notes[i])
  $('proof').textContent=halo?'The aligned side recovers all 31,651 nonzero Halo frames. A delayed right channel leaves 30,461 nonzero frames in the mono residual. The waveform shows the unboosted signal.':
    'Bypass cancels 170,932 nonzero samples per side. All four takes have identical Main samples. In the loss test a dropped frame and a damaged sample each mute one block. Charlie’s new generation needs approval and three more blocks.'
}
function stop(panic=false){
  playing=false
  cut()
  cancelAnimationFrame(tick)
  $('play').textContent='▶  Play'
  if(panic){
    stopped=true
    here=left
    if(api&&!busy)api.silence()
  }
  readout()
}
function run(){
  if(!playing)return
  here=Math.min(end,Math.max(left,Math.floor((performance.now()-anchor)*48)))
  if(here>=end)return stop()
  readout()
  tick=requestAnimationFrame(run)
}
function start(){
  if(busy||!rows)return
  if(here>=end)here=left
  stopped=false
  playing=true
  $('play').textContent='Ⅱ  Pause'
  anchor=performance.now()-here/48
  playFromHere()
  cancelAnimationFrame(tick)
  tick=requestAnimationFrame(run)
}
function jump(n){
  here=Math.max(left,Math.min(end-1,n))
  if(playing)start()
  else readout()
}
function windowAt(segment){
  cue=segment
  ;[left,end]=places[cue]
  if(halo&&cue===1)end=480000
  $('seek').min=left
  $('seek').max=end-1
  light('cue',cue)
  jump(left)
  draw()
}
async function load(id){
  const key=++request,resume=playing
  stop()
  busy=true
  $('play').disabled=$('rewind').disabled=$('seek').disabled=true
  message('Rendering '+names[id]+'…')
  refresh()
  if(loaded!==id){
    if(!api.begin_take(id))throw Error('The performance could not start.')
    const next=new Int16Array(size)
    let stamp=performance.now()
    for(let k=0;k<16000;k+=50){
      const ptr=api.advance(50)
      if(!ptr)throw Error('Invalid render block '+k)
      next.set(new Int16Array(ram.buffer,ptr,stride*50),k*stride)
      if(performance.now()-stamp>26){
        await new Promise(resolve=>setTimeout(resolve,0))
        if(request!==key)return
        stamp=performance.now()
      }
    }
    if(!api.silence())throw Error('Mute check failed.')
    rows=next
    loaded=id
  }
  busy=false
  $('play').disabled=$('rewind').disabled=$('seek').disabled=false
  windowAt(cue)
  if(resume&&!stopped)start()
}
function choose(next,section){
  take=next
  cue=section
  output=3
  load(take).catch(error)
}
async function init(){
  api=(await WebAssembly.instantiate(Uint8Array.from(atob(binary),c=>c.charCodeAt(0)),{})).instance.exports
  api._initialize()
  ram=new Uint8Array(api.memory.buffer)
  if(location.protocol!=='file:')$('back').hidden=$('offline').hidden=false
  for(const [id,text] of Object.entries(downloads))
    $(id).href=URL.createObjectURL(new Blob([text],{type:'text/csv'}))
  group('take').forEach((button,id)=>button.onclick=()=>choose(id,id>1?id-1:0))
  group('shift').forEach((button,id)=>button.onclick=()=>{
    skew=id
    output=3
    refresh()
    windowAt(1)
  })
  group('out').forEach((button,id)=>button.onclick=()=>{
    output=id
    refresh()
    draw()
    readout()
    playFromHere()
  })
  group('cue').forEach((button,id)=>button.onclick=()=>windowAt(id))
  $('halo').onclick=()=>{
    halo=true
    skew=0
    output=0
    cue=1
    load(2).catch(error)
  }
  $('reed').onclick=()=>{
    halo=false
    choose(take,take>1?take-1:0)
  }
  $('seek').oninput=e=>jump(Number(e.target.value))
  $('play').onclick=()=>playing?stop():start()
  $('rewind').onclick=()=>jump(left)
  $('panic').disabled=false
  $('panic').onclick=()=>stop(true)
  window.addEventListener('keydown',e=>{if(e.key==='Escape'&&!e.repeat)stop(true)})
  window.addEventListener('pagehide',()=>stop(true))
  new ResizeObserver(draw).observe($('wave'))
  await load(take)
}
init().catch(error)
