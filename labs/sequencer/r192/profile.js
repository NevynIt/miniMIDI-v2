'use strict';
// R188 and R189 layouts. Addresses, patterns and steps are zero based.
function requireFit(ok, reason){if(!ok)throw Error(reason)}
const range=n=>Array.from({length:n},(_,i)=>i);
function read(bytes){
 const rhythm=String.fromCharCode(...bytes.slice(0,4))==='RUSE';
 const size=rhythm?169092:160780;
 const word=i=>new DataView(bytes.buffer,bytes.byteOffset).getUint32(i,true);
 requireFit(bytes.length===size && word(4)===size && (rhythm||word(0)===0x52455355),'Unknown or truncated .ncs file');
 requireFit(rhythm?word(8)===0&&[1,2,4,12,13].includes(word(12)):word(8)<=1&&word(12)<=13,'Unknown session revision');
 requireFit(bytes[52]>=40&&bytes[52]<=240&&bytes[53]>=20&&bytes[53]<=80,'Unknown timing');
 function chain(o){
  const a=bytes[o],b=bytes[o+1];
  return a<=b&&b<8?range(b-a+1).map(i=>a+i):[];
 }
 const names=rhythm?range(8).map(i=>'Sample '+(i+1)):['Synth 1','Synth 2','Drum 1','Drum 2','Drum 3','Drum 4','MIDI 1','MIDI 2'];
 const tracks=names.map((name,t)=>({name,chain:chain(708+4*t),patterns:range(8).map(p=>{
   const i=t*8+p, drum=!rhythm&&t>=2&&t<6;
   const o=rhythm?996+i*2600:i<16?1636+3240*i:drum?52724+1704*(i-16):0x1a5fc+3240*(i-48);
   const [end,start,rate,dir]=bytes.slice(o,o+4);
   requireFit(start<=end&&end<32&&rate<8&&dir<4,'Unknown settings at '+o);
   const steps=range(32).map(j=>{
    const notes=[];
    let prob;
    if(rhythm||drum){
     const x=o-256+j*8, mask=rhythm?bytes[x+2]:bytes[o-32+j];
     const vel=rhythm?bytes[x+3]:bytes[o-128+j];
     prob=rhythm?bytes[x+4]:bytes[o-96+j];
     const sample=rhythm?bytes[x+5]:bytes[o-64+j];
     requireFit(mask<=63,'Unknown hit mask');
     for(let m=0;m<6;m++)if(mask&(1<<m))notes.push({key:rhythm?bytes[x]:[36,42,38,46][t-2],gate:rhythm?bytes[x+1]:2,delay:m,vel,sample});
    }else{
     const x=o-896+j*28;
     prob=bytes[x+1];
     requireFit(bytes[x]<=63,'Unknown note mask');
     for(let k=0;k<6;k++)if(bytes[x]&(1<<k)){
       const [key,gate,delay,vel]=bytes.slice(x+4+k*4,x+8+k*4);
       notes.push({key,gate,delay,vel});
     }
    }
    const lock=bytes[o+40+Math.floor(j*192/(end+1))];
    return {notes,prob,tone:j<=end&&lock<128?lock:null};
   });
   return {start,end,rate,dir,steps};
 })}));
 const scenes=range(16).map(i=>bytes[56+i*40]===1?range(8).map(t=>chain(64+i*40+(rhythm?t:[0,1,4,5,6,7,2,3][t])*4)):null);
 return {rhythm,bpm:bytes[52],swing:bytes[53],tracks,scenes};
}
function example(rhythm){
 const b=new Uint8Array(rhythm?169092:160780);
 b.set(new TextEncoder().encode(rhythm?'RUSE':'USER'));
 new DataView(b.buffer).setUint32(4,b.length,true);b[12]=1;b[52]=120;b[53]=50;
 const s=read(b);
 s.scenes=[range(8).map(()=>[0,1]),range(8).map(()=>[1])];
 s.tracks.forEach((lane,t)=>{
 lane.chain=[0,1];
 lane.patterns.forEach((pat,p)=>{
 pat.end=15;pat.rate=3;
 pat.steps.forEach((step,j)=>{
 step.tone=null;step.prob=7;
 if(p>1||j>15)return;
 const hits=[[0,3,6,10,12],[2,6,10,14],[0,4,8,11],[2,5,7,10,13,15],[4,12],[7,15]][t];
 if(!hits?.includes(j))return;
 step.notes=[{key:t<2?[50,57,60,65,62][hits.indexOf(j)]+p*5+t*12:[36,42,38,46][t-2],gate:t<2?9:2,vel:t===3?55:96,delay:t===3?1:0}];
 if(t===0)step.tone=j*8;
 if(j===15)step.prob=5;
 });
 });
 });
 return s;
}
// One seeded decision per chord or roll. One song per lane keeps capacity
// independent. The shared core owns clock, gates, chaining and release order.
function schedule(core,s,t,chain,seed=1,window=128,limit=0){
 requireFit(chain.length&&chain.length<=8&&chain.every(i=>Number.isInteger(i)&&i>=0&&i<8),'Unknown chain');
 requireFit(core.begin(s.bpm),'Tempo refused');
 let ticks=0, random=seed>>>0;
 const draw=()=>random=(Math.imul(random,1664525)+1013904223)>>>0;
 for(const [slot,p] of chain.entries()){
  const pat=s.tracks[t].patterns[p];
  const unit=[2,3,4,6,8,12,16,24][pat.rate]*120000;
  let order=range(pat.end-pat.start+1).map(j=>j+pat.start);
  if(pat.dir===1)order.reverse();
  if(pat.dir===2)order.push(...order.slice(1,-1).reverse());
  if(pat.dir===3)for(let k=order.length-1;k>0;k--){
   let i=draw()%(k+1);[order[i],order[k]]=[order[k],order[i]];
  }
  requireFit(core.pattern(slot,unit*order.length),'Pattern refused');
  ticks+=unit*order.length;
  const add=(...args)=>requireFit(core.add(slot,...args),'Event capacity exceeded or invalid step');
  order.forEach((j,k)=>{
   const step=pat.steps[j],base=k*unit;
   const shift=k%2?Math.round(unit*(s.swing-50)/50):0;
   add(base,0,176,118,p*16+(j>>1));
   add(base,0,176,119,j);
   if(step.tone!==null)add(base,0,176,74,step.tone);
   requireFit(step.prob<=7,'Unknown probability');
   if((draw()>>>29)>step.prob)return;
   for(const n of step.notes){
    requireFit(n.delay<6&&n.vel>0&&n.vel<128&&n.key<=128,'Unsupported active note');
    const at=base+Math.min(unit-1,shift+n.delay*unit/6);
    add(at,Math.max(1,n.gate&127)*unit/6,144,Math.min(n.key,127),n.vel);
   }
  });
 }
 const frames=limit||Math.ceil(ticks*1000/(s.bpm*1000));
 requireFit(frames<=2880000,'Preview exceeds 60 seconds');
 const count=core.run(chain.length,frames,window);
 requireFit(count>=0,'Trace or voice capacity exceeded');
 const data=new Uint32Array(core.memory.buffer,core.data(),count*5);
 return {frames,events:range(count).map(i=>Array.from(data.subarray(i*5,i*5+5)))};
}
if(typeof module!=='undefined')module.exports={read,schedule,example};
