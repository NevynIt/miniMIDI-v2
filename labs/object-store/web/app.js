'use strict';
const $=id=>document.getElementById(id);
const data=JSON.parse($('data').textContent);
const decode=str=>Uint8Array.from(atob(str),ch=>ch.charCodeAt(0));
const fmt=x=>x.toLocaleString('en-US');
const icon=name=>'<svg aria-hidden="true"><use href="#'+name+'"/></svg>';
const engine=new WebAssembly.Instance(new WebAssembly.Module(decode(data.wasm))).exports;
engine._initialize();
const RAM=engine.memory.buffer, durations=new Uint32Array(RAM,engine.durations(),1024);
const historyU=new Uint32Array(RAM,engine.history(),10240);
const historyF=new Float32Array(RAM,engine.history(),10240);
const readResult=ptr=>Array.from(new Float64Array(RAM,ptr,7));
let trace, streams, capacity, usb, stats, worst, running=false, raf, prior=0;
/* SOUND */
function choices(id, options, start, change){
  $(id).innerHTML=options.map(([value,name])=>'<label><input type="radio" name="'+id+'" value="'+value+'" '+(value===start?'checked':'')+'><span>'+name+'</span></label>').join('');
  $(id).onchange=change;
}
function selected(id){return Number($(id).querySelector(':checked').value)}
function pick(id,n){$(id).querySelector('[value="'+n+'"]').checked=true}
function range(input){
  input.style.setProperty('--progress',100*(input.value-input.min)/(input.max-input.min)+'%');
}
function metrics(id,rows){
  $(id).innerHTML=rows.map(([name,value,unit,cls=''])=>'<div class="stat"><span>'+name+'</span><strong class="'+cls+'">'+value+' <small>'+unit+'</small></strong></div>').join('');
}
function createMeters(){
  let cables='',cells='';
  for(let i=0;i<streams;i++){
    const end=256*(i+.5)/streams, start=93+10*(i-(streams-1)/2);
    const path='M0 '+start+' C96 '+start+' 92 '+end+' 190 '+end;
    cables+='<path d="'+path+'"/><circle cx="190" cy="'+end+'" r="3.1"/>';
    cells+='<div class="meter"><span>0'+(i+1)+'</span><b><i></i></b><strong></strong></div>';
  }
  $('cables').innerHTML=cables;
  $('meters').innerHTML=cells;
}
function show(index){
  $('position').value=index+1;
  range($('position'));
  const ms=(historyU[index*10]/1000).toFixed(1);
  $('counter').textContent='Read '+fmt(index+1)+' / 1,024';
  $('atTime').textContent=ms+' ms';
  $('tip').textContent='#'+fmt(index+1)+' · '+(trace[index]/1000).toFixed(3)+' ms';
  $('pointer').style.left='calc('+index/1023*100+'% - 1px)';
  for(let i=0;i<streams;i++){
    const bar=$('meters').children[i];
    const value=historyF[index*10+2+i], percent=Math.round(value*100);
    const lit=i===index%streams;
    bar.className='meter'+(lit?' active':'')+(value===0?' dry':value<.25?' low':'');
    bar.querySelector('i').style.setProperty('--empty',(1-value)*100+'%');
    const label=bar.querySelector('strong');
    label.textContent=value>0 && percent===0?'<1%':percent+'%';
    bar.title='Stream '+(i+1)+' · '+Math.floor(value*capacity*1024)+' bytes before refill';
    $('cables').children[2*i].setAttribute('class',lit?'lit':'');
    $('cables').children[2*i+1].setAttribute('class',lit?'lit':'');
  }
}
function stop(){
  if(sound.streams())return sound.stop();
  running=false;
  cancelAnimationFrame(raf);
  $('run').innerHTML=icon('play')+'<span>Replay</span>';
  $('sdView').classList.remove('playing');
}
function beginReplay(){
  cancelAnimationFrame(raf);
  running=true;
  $('sdView').classList.add('playing');
  $('run').innerHTML=icon('pause')+'<span>Pause</span>';
}
function play(){
  if(running){stop();return}
  let offset=Number($('position').value)-1;
  if(offset===1023)offset=0;
  if(sound.enabled())return sound.play(offset/64);
  beginReplay();
  prior=performance.now();
  function frame(now){
    const next=Math.min(1023,offset+Math.floor(Math.max(0,now-prior)*.064));
    if(+ $('position').value!==next+1)show(next);
    if(next===1023)stop();else raf=requestAnimationFrame(frame);
  }
  raf=requestAnimationFrame(frame);
}
function plot(){
  const canvas=$('graph'),w=canvas.clientWidth,h=canvas.clientHeight;
  if(!w||!trace)return;
  const scale=Math.min(3,devicePixelRatio||1);
  canvas.width=w*scale; canvas.height=h*scale;
  const ctx=canvas.getContext('2d');
  ctx.scale(scale,scale);
  const x=i=>i*w/1023, y=t=>h-3-(h-10)*t/trace[worst];
  ctx.strokeStyle='#e2e4da';ctx.lineWidth=1;
  for(let p=0;p<4;p++){
    ctx.beginPath();ctx.moveTo(0,h-2-p*(h-10)/3);ctx.lineTo(w,h-2-p*(h-10)/3);ctx.stroke();
  }
  ctx.beginPath();ctx.moveTo(0,h-2);
  trace.forEach((v,i)=>ctx.lineTo(x(i),y(v)));
  ctx.lineTo(w,h-2);ctx.fillStyle='#cae3d8';ctx.fill();
  ctx.beginPath();trace.forEach((v,i)=>ctx.lineTo(x(i),y(v)));
  ctx.lineWidth=1.5;ctx.strokeStyle='#297354';ctx.stroke();
  for(let i=0;i<1024;i++){
    if(i===worst||trace[i]>2000){
      ctx.beginPath();ctx.arc(x(i),y(trace[i]),3.4,0,Math.PI*2);
      ctx.fillStyle='#ef5624';ctx.fill();
    }
  }
}
const speed=x=>Number(x)/100+'×';
function update(){
  stop();
  streams=selected('counts');capacity=selected('buffers');
  const source=$('source').value, pitch=+$('pitch').value;
  const rate=480*Number($('depth').value)*pitch;
  trace=data.sd[source+streams];
  durations.set(trace);
  stats=readResult(engine.replay(streams,rate,capacity));
  const [supply,low,avg,episodes,,first]=stats;
  const demand=rate*streams, ok=!episodes && demand<=supply;
  $('status').classList.toggle('warn',!ok);
  $('status').textContent=ok?'Stable':episodes?'Underruns':'Over budget';
  $('rate').textContent=speed(pitch);range($('pitch'));
  $('pitch').setAttribute('aria-valuetext',speed(pitch));
  const total=streams*capacity;
  $('footerText').textContent='48 kHz stereo · '+total+' KiB buffered · Timed replay';
  metrics('numbers',[
    ['Card speed',(supply/1e6).toFixed(2),'MB/s'],
    ['Demand',(demand/1e6).toFixed(2),'MB/s',demand>supply?'bad':''],
    ['Lowest fill',(low/1024).toFixed(2),'KiB'],
    ['Underruns',fmt(episodes),'',episodes?'bad':'ok']
  ]);
  const sorted=[...trace].sort((a,b)=>a-b);
  worst=trace.indexOf(sorted[1023]);
  const q=p=>(sorted[Math.ceil(p*1024)-1]/1000).toFixed(3);
  $('chartStats').innerHTML=[['Median',q(.5)],['P95',q(.95)],['P99',q(.99)],['Max',q(1)]]
    .map(([k,v])=>'<span>'+k+' <b>'+v+' ms</b></span>').join('');
  $('challenge').textContent=streams===8&&pitch===200?'Try four streams':'Try 8 streams at 2×';
  let result=episodes?'First empty buffer at '+(first/1000).toFixed(2)+' ms. ':
    'The buffers stayed ahead of all 1,024 reads. ';
  if(demand>supply)result+='Reduce the stream count or playback rate to bring demand below card speed.';
  else if(episodes)result+='A stall emptied a buffer. Try more space per stream.';
  else result+='Average fill was '+(avg/1024).toFixed(2)+' KiB per stream.';
  $('insight').textContent=result;
  sound.set('streams',[{
    name:'Buffer arpeggio',seconds:16,
    description:streams+' stream'+(streams===1?'':'s')+' · '+speed(pitch)+' · Empty buffers fall silent',
    render:music.buffers,begin:beginReplay,
    position:time=>{const i=Math.min(1023,Math.floor(time*64));if(+$('position').value!==i+1)show(i)},
    finish:ended=>{if(ended)show(1023);stop()}
  }]);
  createMeters();show(+$('position').value-1);plot();
}
choices('counts',[1,2,4,8].map(n=>[n,n]),8,update);
choices('buffers',[4,8,16,32].map(n=>[n,n+' KiB']),8,update);
$('ticks').innerHTML=[50,100,150,200].map(n=>'<button value="'+n+'">'+speed(n)+'</button>').join('');
$('ticks').onclick=e=>{if(e.target.value){$('pitch').value=e.target.value;update()}};
$('pitch').oninput=update;
$('source').onchange=$('depth').onchange=update;
$('run').onclick=play;
$('challenge').onclick=()=>{
  const reduce=streams===8 && +$('pitch').value===200;
  pick('counts',reduce?4:8);pick('buffers',8);
  $('pitch').value=200;$('depth').value=4;
  update();
  $('sdView').scrollIntoView({block:'start'});
};
$('next').onclick=()=>{stop();show(+$('position').value%1024)};
$('slow').onclick=()=>{stop();show(worst)};
$('position').oninput=e=>{stop();show(+e.target.value-1)};
$('reset').onclick=()=>{
  pick('counts',8);pick('buffers',8);
  $('source').value='wav';$('depth').value=4;$('pitch').value=100;
  $('position').value=$('position').defaultValue;update();
};
const seek=e=>{
  stop();
  const box=$('graph').getBoundingClientRect();
  show(Math.round(Math.min(1,Math.max(0,(e.clientX-box.left)/box.width))*1023));
};
$('graph').onpointerdown=e=>{$('graph').setPointerCapture(e.pointerId);seek(e)};
$('graph').onpointermove=e=>{if($('graph').hasPointerCapture(e.pointerId))seek(e)};
new ResizeObserver(plot).observe($('graph'));
document.addEventListener('visibilitychange',()=>{if(document.hidden)stop()});
function save(name,bytes,type){
  const a=document.createElement('a');
  a.href=URL.createObjectURL(new Blob([bytes],{type}));a.download=name;
  a.click();setTimeout(()=>URL.revokeObjectURL(a.href),10000);
}
$('export').onclick=()=>{
  if(usb){
    const version=selected('versions');
    const key=version===1?'v1':'new';
    save('studio-v'+version+'.csv','case,index,sectors,us\n'+data.usb[key].map(([n,t],i)=>[key,i,n,t].join(',')).join('\n')+'\n','text/csv');
  }else{
    const src=$('source').value;
    save(src+'-'+streams+'-streams.csv','source,streams,request,us\n'+trace.map((t,i)=>[src,streams,i,t].join(',')).join('\n')+'\n','text/csv');
  }
};

// Reassemble the same framed response the bench receiver gets. Only complete,
// pinned kit members can reach the ZIP writer. Never execute drive content.
function readKit(size,version){
  const view=new DataView(RAM,engine.wire(),size);
  const bytes=new Uint8Array(RAM,engine.wire(),size);
  let p=0;
  const files=data.files[version].map(([name,length,crc])=>{
    const out=new Uint8Array(length);
    let at=0;
    for(;;){
      const n=view.getUint16(p,true);p+=2;
      if(!n)break;
      if(n>2048 || at+n>length)throw Error('Invalid frame');
      out.set(bytes.subarray(p,p+n),at);at+=n;p+=n;
    }
    if(at!==length || view.getUint32(p,true)!==crc)throw Error('Unexpected kit');
    p+=4;
    return {name,out,crc};
  });
  if(p!==size)throw Error('Trailing data');
  return files;
}
// ZIP store, six known filenames. Preserve the CRC of each served file.
function archive(files,folder='miniMIDI'){
  const head=[],dir=[];
  let offset=0,bytes=0;
  const nameBytes=new TextEncoder();
  for(const file of files){
    const name=nameBytes.encode(folder+'/'+file.name), n=file.out.length;
    const local=new Uint8Array(30), central=new Uint8Array(46);
    const l=new DataView(local.buffer), c=new DataView(central.buffer);
    l.setUint32(0,0x04034b50,true);l.setUint16(4,20,true);
    l.setUint16(12,((2026-1980)<<9)|(12<<5)|20,true);
    l.setUint32(14,file.crc,true);l.setUint32(18,n,true);l.setUint32(22,n,true);
    l.setUint16(26,name.length,true);
    c.setUint32(0,0x02014b50,true);c.setUint16(4,20,true);
    central.set(local.subarray(4),6);c.setUint32(42,offset,true);
    head.push(local,name,file.out);dir.push(central,name);
    offset+=30+name.length+n;bytes+=46+name.length;
  }
  const end=new DataView(new ArrayBuffer(22));
  end.setUint32(0,0x06054b50,true);
  end.setUint16(8,files.length,true);end.setUint16(10,files.length,true);
  end.setUint32(12,bytes,true);end.setUint32(16,offset,true);
  return new Blob([...head,...dir,end]);
}
let stamp=0,kit=[];
async function checkDrive(){
  const version=selected('versions'),fault=+$('fault').value,ticket=++stamp;
  sound.set('studio',[],'Checking the virtual drive…');
  $('getKit').disabled=true;kit=[];$('checked').textContent='';$('files').replaceChildren();
  $('answer').textContent='Checking the FAT16 image…';
  metrics('usbNumbers',[
    ['Flash saved','94.0','%'],
    ['Extra static RAM','9,288','B'],
    ['Board read',version===1?'1.257':'1.259','s'],
    ['PC transfer',version===1?'70.57':'70.59','s']
  ]);
  try{
    const source=new Blob([decode(data.disks[version])]).stream().pipeThrough(new DecompressionStream('gzip'));
    const img=new Uint8Array(await new Response(source).arrayBuffer());
    if(!usb||ticket!==stamp)return;
    new Uint8Array(RAM,engine.disk(),1048576).set(img);
    durations.set(data.usb[version===1?'v1q':'newq'].map(r=>r[1]));
    const [ok,size,count,during,after]=readResult(engine.snapshot(fault));
    if(ok)kit=readKit(size,version);
    const outcome=['Six files verified','Drive missing','Page check failed','Drive removed'][fault];
    if(!fault && !ok)throw Error('Could not verify the kit');
    $('answer').classList.toggle('fail',!ok);
    $('answer').innerHTML='<strong>'+outcome+'</strong>'+count+' reads · '+fmt(during+after)+' simulated MIDI events, including '+after+' after '+(ok?'load':'failure')+'.';
    $('checked').textContent=ok?'v'+version+' · '+fmt(kit.reduce((v,f)=>v+f.out.length,0))+' B':'0 files released';
    $('files').innerHTML=ok?kit.map(f=>'<button aria-label="Inspect '+f.name+'">'+icon('file')+f.name+icon('check')+'<small>'+fmt(f.out.length)+' B · '+f.crc.toString(16).padStart(8,'0')+'</small></button>').join(''):
      '<p>Studio unavailable. No partial files were released. Select Connected to retry.</p>';
    $('getKit').disabled=!ok;
    sound.set('studio',music.studio(ok,during+after));
  }catch(e){
    $('answer').textContent='Unable to load this image. Try a current browser with gzip support.';
    $('answer').classList.add('fail');console.error(e);
  }
}
$('files').onclick=e=>{
  const button=e.target.closest('button');
  if(!button)return;
  const f=kit[Array.from($('files').children).indexOf(button)];
  if(!f)return;
  const limit=4096;
  $('filename').textContent=f.name;
  $('filemeta').textContent=fmt(f.out.length)+' bytes · CRC32 '+f.crc.toString(16).padStart(8,'0');
  $('contents').textContent=new TextDecoder().decode(f.out.slice(0,limit))+
    (f.out.length>limit?'\n… Showing the first 4 KiB only.':'');
  sound.stop();
  $('inspect').showModal();
  $('contents').scrollTop=0;
};
choices('versions',[[1,'Original'],[2,'USB v2']],2,checkDrive);
$('fault').onchange=checkDrive;
$('usbReset').onclick=()=>{pick('versions',2);$('fault').value='0';checkDrive()};
$('getKit').onclick=()=>{if(kit.length===6)save('miniMIDI-Studio-v'+selected('versions')+'.zip',archive(kit),'application/zip')};
/* SAVES */
/* RESTORE */
/* DRIVES */
/* BANK */
/* MEDIA */
function route(){
  stop();
  for(const d of document.querySelectorAll('dialog[open]'))d.close();
  const media=location.hash==='#media';
  usb=location.hash==='#studio';
  const drives=location.hash==='#drives', bank=location.hash==='#bank';
  const saves=location.hash==='#saves', restoring=location.hash==='#restore';
  sound.select(media?'media':bank?'bank':drives?'drives':restoring?'restore':saves?'saves':usb?'studio':'streams');
  for(const [key,visible] of [['Media',media],['Bank',bank],['Drives',drives],['Restore',restoring],['SD',!usb&&!saves&&!restoring&&!drives&&!bank&&!media],['USB',usb],['Saves',saves]]){
    $(key.toLowerCase()+'View').hidden=$('about'+key).hidden=!visible;
    if(visible)$('link'+key).setAttribute('aria-current','page');
    else $('link'+key).removeAttribute('aria-current');
  }
  $('export').hidden=saves||restoring||drives||bank||media;
  $('export138').hidden=!media;
  $('bankZip').hidden=!bank;
  $('launcherZip').hidden=!drives;
  $('report91').hidden=!restoring;
  $('savedZip').hidden=!saves;
  $('origin').textContent=saves?'R65 · Offline FAT16 tests':'RP2040 measurements';
  if(media){
    $('origin').textContent='R138 · PiZero RP2040';
    $('footerText').textContent='SPI0 · 20.83 MHz · FAT32 · 16 KiB clusters';
    $('lead').textContent='Can a microSD card keep up with a 24-bit stereo sample?';
    openMedia();
    return;
  }
  if(bank){
    $('origin').textContent='R103 · Alpha RP2350';
    $('footerText').textContent='Black hub · USB host · FAT16 · 120 MHz';
    $('lead').textContent='How quickly can Alpha load NIGHT 8 from a USB stick?';
    openBank();
    return;
  }
  if(drives){
    $('origin').textContent='R114 · Offline USB tests';
    $('footerText').textContent='Live · RP2350 build · Synthetic media';
    $('lead').textContent='What can a computer read over one USB cable?';
    openDrives();
    return;
  }
  if(restoring){
    $('origin').textContent='R91 · Offline restore';
    $('lead').textContent='Can yesterday’s song play on today’s synth?';
    $('footerText').textContent='R46 + R65 · Private FAT16 copy · 48 kHz';
    openRestore();
    return;
  }
  if(saves){
    $('lead').textContent='What survives an interrupted save?';
    $('footerText').textContent='R46 NIGHT 8 · WebAssembly · Virtual card';
    openSaves();
    return;
  }
  $('lead').textContent=usb?'How much flash does moving Studio to USB save?':'How many audio streams can one SD card sustain?';
  if(usb){
    $('footerText').textContent='USB host · Read-only FAT16 · Simulated MIDI';
    checkDrive();
  } else update();
}
$('help').onclick=()=>{sound.stop();stop();$('notes').showModal()};
$('dismiss').onclick=()=>$('notes').close();
$('closeFile').onclick=()=>$('inspect').close();
for(const dialog of document.querySelectorAll('dialog')){
  dialog.onclick=e=>{
    const b=dialog.getBoundingClientRect();
    if(e.target===dialog && (e.clientX<b.left||e.clientX>b.right||e.clientY<b.top||e.clientY>b.bottom))dialog.close();
  };
}
window.addEventListener('hashchange',route);
route();
