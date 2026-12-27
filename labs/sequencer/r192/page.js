'use strict';
const $=id=>document.getElementById(id);
const clock=new WebAssembly.Instance(new WebAssembly.Module(Uint8Array.from(atob('CLOCK64'),x=>x.charCodeAt(0)))).exports;
clock._initialize();
let shown=[],song,t,j,page,solo,plans,node,pcm,start,raf,playing=false,historyEdits=[],files=[];
const option=(id,name,value)=>$(id).add(new Option(name,value));
['1/32T','1/32','1/16T','1/16','1/8T','1/8','1/4T','1/4'].forEach((v,i)=>option('rate',v,i));
function order(i){
 const mode=+$('mode').value;
 if(mode<8)return [mode];
 return mode===8?song.tracks[i].chain:song.scenes[mode-9][i];
}
function load(s,name){
 stop();shown=[];song=s;t=j=page=0;solo=false;historyEdits=[];
 $('mode').replaceChildren();
 range(8).forEach(i=>option('mode','Pattern '+(i+1),i));
 option('mode','Saved chains',8);
 song.scenes.forEach((v,i)=>{if(v)option('mode','Scene '+(i+1),9+i)});
 $('info').textContent=(s.rhythm?'Rhythm':'Tracks')+' · '+name;
 draw();
}
function current(i){return song.tracks[i].patterns[order(i)[0]??0]}
function edit(f){
 historyEdits.push(structuredClone(song));if(historyEdits.length>12)historyEdits.shift();
 f();refresh();
}
function refresh(){const active=playing;stop();draw();if(active)play()}
function draw(){
 $('tempo').value=song.bpm;$('solo').setAttribute('aria-pressed',String(solo));
 $('undo').disabled=!historyEdits.length;
 $('grid').replaceChildren();
 song.tracks.forEach((lane,i)=>{
 const pat=current(i),row=document.createElement('div');row.className='row';
 const label=document.createElement('button');label.textContent=lane.name+' · '+((order(i)[0]??0)+1);
 label.onclick=()=>{t=i;if(solo)refresh();else draw()};row.append(label);
 for(let k=page;k<page+16;k++){
 const cell=document.createElement('button');cell.textContent=k+1;
 cell.className=[pat.steps[k].notes.length?'hit':'',k===j&&i===t?'selected':'',k<pat.start||k>pat.end?'outside':''].join(' ');
 cell.onclick=()=>{if(playing&&+$('mode').value>=8){$('mode').value=shown[i]??0;stop()}t=i;j=k;if(solo)refresh();else draw()};row.append(cell);
 }
 $('grid').append(row);
 });
 const pat=current(t),step=pat.steps[j],n=step.notes[0];
 $('focus').textContent=song.tracks[t].name+' / step '+(j+1);
 $('toggle').textContent=n?'Clear step':'Add hit';
 $('toggle').onclick=()=>edit(()=>{step.notes=n?[]:[{key:60,vel:96,gate:4,delay:0}]});
 $('dir').selectedIndex=pat.dir;$('rate').selectedIndex=pat.rate;
 $('edit').replaceChildren();
 function number(label,obj,key,min,max){
 const l=document.createElement('label'),x=document.createElement('input');
 const offset=obj===pat?1:0;
 l.textContent=label+' ';Object.assign(x,{type:'number',min:min+offset,max:max+offset,value:(obj[key]??-1)+offset});
 x.onchange=()=>{if(!x.value||!x.checkValidity()){draw();return}edit(()=>obj[key]=+x.value===-1?null:+x.value-offset)};
 l.append(x);$('edit').append(l);
 }
 number('Chance',step,'prob',0,7);number('Tone (−1 off)',step,'tone',-1,127);
 if(n){number('Pitch',n,'key',0,127);number('Velocity',n,'vel',1,127);number('Gate',n,'gate',1,96);number('Micro',n,'delay',0,5)}
 number('First',pat,'start',0,pat.end);number('Last',pat,'end',pat.start,31);
 number('Swing',song,'swing',20,80);
 const running=playing&&+$('mode').value>=8;
 if(running)$('focus').textContent='Select a step to stop and edit its pattern';
 document.querySelectorAll('#edit input,#dir,#rate,#toggle').forEach(el=>el.disabled=running);
 $('chain').value=order(t).map(x=>x+1).join(' ');
 $('chain').disabled=+$('mode').value<8;
 $('bank').textContent=page?'Show 1–16':'Show 17–32';
}
function render(){
 plans=range(8).map(i=>schedule(clock,song,i,order(i),i+1));
 const duration=Math.max(...plans.map(p=>p.frames));
 pcm=new Float32Array(duration);
 let attacks=0;
 plans.forEach((plan,i)=>{

 const gates=new Map(),marks=[];let tone=42,slot=0;
 for(const [f,status,a,b,id] of plan.events){
 if(status===128)gates.set(id,f);
 if(status===176&&a===118)slot=b>>4;
 if(status===176&&a===119)marks.push([f,slot,b]);
 }
 plan.marks=marks;
 if(solo&&i!==t)return;
 for(let base=0;base<duration;base+=plan.frames){
 for(const [f,status,key,v,id] of plan.events){
 if(f+base>=duration)break;
 if(status===176&&key===74)tone=v;
 if(status!==144)continue;
 requireFit(++attacks<=5000,'Preview exceeds 5000 attacks');
 const drum=!song.rhythm&&i>=2&&i<6;
 const freq=440*2**((key-69)/12),len=Math.min(duration-base-f,(gates.get(id)??plan.frames)-f,48000);
 for(let u=0;u<len;u++){
 const phase=2*Math.PI*freq*u/48000;
 const x=drum?Math.sin(phase*1.6+10*(1-Math.exp(-u/500))):Math.sin(phase)+tone/300*Math.sin(phase*2);
 pcm[base+f+u]+=x*v/1700*Math.min(1,u/36,(len-u)/150)*Math.exp(-u/(drum?1150:13000));
 }
 }
 }
 });
 $('report').textContent=attacks+' attacks · '+(duration/48000).toFixed(2)+' s · 48 kHz · '+(attacks?'seeded loop':'no active notes');
}
function cut(){if(node){node.stop();node.disconnect();node=null}}
function phase(){return Math.floor((performance.now()-start)*48)%pcm.length}
function listen(){
 cut();if(!playing||!LabSound.listening)return;
 const c=LabSound.context(),buf=c.createBuffer(1,pcm.length,48000);buf.copyToChannel(pcm,0);
 node=c.createBufferSource();node.buffer=buf;node.loop=true;node.connect(LabSound.output);node.start(0,phase()/48000);
}
function paint(){
 const f=phase();
 const heads=plans.map(p=>p.marks?.findLast(m=>m[0]<=f%p.frames));
 const h=heads[t];
 if(h&&page!==16*(h[2]>>4)){page=16*(h[2]>>4);draw()}
 document.querySelectorAll('.row').forEach((r,i)=>{
 const m=heads[i];r.querySelector('.now')?.classList.remove('now');
 if(!m)return;shown[i]=m[1];
 r.firstChild.textContent=song.tracks[i].name+' · '+(m[1]+1);
 const pat=song.tracks[i].patterns[m[1]];
 for(let k=0;k<16;k++){
 let el=r.children[k+1];el.classList.toggle('now',page+k===m[2]);
 el.classList.toggle('hit',!!pat.steps[page+k].notes.length);
 el.classList.toggle('outside',page+k<pat.start||page+k>pat.end);
 }
 });
 raf=requestAnimationFrame(paint);
}
function stop(){playing=false;cut();cancelAnimationFrame(raf);$('play').disabled=false;$('report').textContent='Stopped';if(song)draw()}
function play(){
 try{render();start=performance.now();playing=true;draw();$('play').disabled=true;listen();paint()}
 catch(e){stop();$('report').textContent=e.message}
}
LabSound.onMonitor(listen);window.addEventListener('pagehide',stop);
$('play').onclick=play;$('stop').onclick=stop;
$('tracks').onclick=()=>load(example(false),'Night shift');
$('rhythm').onclick=()=>load(example(true),'Night shift');
$('undo').onclick=()=>{song=historyEdits.pop();refresh()};
$('dir').onchange=()=>edit(()=>current(t).dir=$('dir').selectedIndex);
$('rate').onchange=()=>edit(()=>current(t).rate=$('rate').selectedIndex);
$('tempo').onchange=()=>{if($('tempo').value&&$('tempo').checkValidity())edit(()=>song.bpm=+$('tempo').value);else draw()};
$('solo').onclick=()=>{solo=!solo;refresh()};
$('chain').onchange=()=>{
 const ids=$('chain').value.trim().split(/\s+/).map(x=>Number(x)-1);
 if(ids.length>8||ids.some(i=>!Number.isInteger(i)||i<0||i>7)){
   draw();$('report').textContent='Choose up to eight pattern numbers from 1 to 8';return;
 }
 edit(()=>{const m=+$('mode').value;if(m===8)song.tracks[t].chain=ids;else song.scenes[m-9][t]=ids});
};
$('mode').onchange=()=>{page=j=0;refresh()};
$('bank').onclick=()=>{page=16-page;j=page;draw()};
load(example(false),'Night shift');
function zip(b){
 const v=new DataView(b.buffer),u=i=>v.getUint16(i,true),w=i=>v.getUint32(i,true);
 let e=b.length-22;
 while(e>=0&&e>=b.length-65557&&w(e)!==0x06054b50)e--;
 requireFit(e>=0&&w(e)===0x06054b50&&u(e+10)<5000,'Invalid or oversized ZIP directory');
 const list=[];let o=w(e+16);
 for(let i=0;i<u(e+10);i++){
 requireFit(w(o)===0x02014b50,'Invalid ZIP entry');
 const name=new TextDecoder().decode(b.subarray(o+46,o+46+u(o+28)));
 const method=u(o+10),len=w(o+20),size=w(o+24),h=w(o+42),crc=w(o+16),flags=u(o+8);
 o+=46+u(o+28)+u(o+30)+u(o+32);
 if(!/\.ncs$/i.test(name)||name.includes('__MACOSX')||name.includes('._'))continue;
 list.push({name,async get(){
 requireFit(!(flags&1)&&[0,8].includes(method)&&len<=200000&&[160780,169092].includes(size)&&w(h)===0x04034b50,'Unsupported ZIP method or session size');
 const offset=h+30+u(h+26)+u(h+28);
 let data=b.slice(offset,offset+len);
 if(method){
 const reader=new Blob([data]).stream().pipeThrough(new DecompressionStream('deflate-raw')).getReader();
 data=new Uint8Array(size);let n=0;
 while(true){
 const {done,value}=await reader.read();if(done)break;
 if(n+value.length>size){await reader.cancel();throw Error('Oversized session')}
 data.set(value,n);n+=value.length;
 }
 requireFit(n===size,'Short session');
 }
 let sum=-1;
 for(const x of data){sum^=x;for(let j=0;j<8;j++)sum=(sum>>>1)^((sum&1)?0xedb88320:0)}
 requireFit((~sum>>>0)===crc,'ZIP checksum mismatch');
 return data;
 }});
 }
 return list;
}
let generation=0;
async function openSession(){
 const id=++generation;
 stop();
 try{
 const f=files[$('files').selectedIndex],b=await f.get();
 if(id===generation)load(read(b),f.name);
 }catch(e){if(id===generation)$('info').textContent=e.message+' · Previous project retained'}
}
$('files').onchange=openSession;
for(const id of ['file','folder'])$(id).onchange=async e=>{
 const input=Array.from(e.target.files);e.target.value='';stop();generation++;
 try{
 let list;
 if(input.length===1&&/\.zip$/i.test(input[0].name)){
 requireFit(input[0].size<=64*1024*1024,'ZIP exceeds 64 MiB');
 list=zip(new Uint8Array(await input[0].arrayBuffer()));
 }else list=input.filter(f=>/\.ncs$/i.test(f.name)&&!f.name.startsWith('._')).map(f=>({
 name:f.webkitRelativePath||f.name,async get(){
 requireFit([160780,169092].includes(f.size),'Unsupported session size');
 return new Uint8Array(await f.arrayBuffer());
 }}));
 requireFit(list.length&&list.length<=128,'Select 1–128 .ncs sessions');
 files=list;$('files').replaceChildren();files.forEach((f,i)=>option('files',f.name,i));
 $('files').hidden=false;await openSession();
 }catch(e){$('info').textContent=e.message+' · Previous project retained'}
};
