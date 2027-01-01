import {lamp,lamps} from './io.js';
// Match port identity, never map a control note to a musical key by pitch alone.
export function ports($,send,report,options={}){
 const {extra=[],apc=true,reset=()=>send(1,[144,81,127]),connect="Connect APC"}=options;
 let disposed=false;
 let access,output,notes,old=new Uint8Array(128),led,inputs=[];
 const ids=['keys','panel','lights','notes'];
 function write(port,message){
   if(port?.state==='connected')try{port.send(message)}catch(e){report(e.message)}
 }
 const active=new Set(),sustain=new Set();
 function sendMidi(bytes){
   if(!notes)return;
   const [s,n,v]=bytes,id=((s&15)<<8)|n;
   if((s&240)===144&&v)active.add(id);
   else if((s&240)===128||(s&240)===144)active.delete(id);
   if((s&240)===176&&n===64){
     if(v>=64)sustain.add(s);else sustain.delete(s);
   }
   write(notes,bytes);
 }
 function releaseOutput(){
   for(const s of sustain)write(notes,[s,64,0]);
   sustain.clear();
   for(const id of active)write(notes,[128+(id>>8),id&127,0]);
   active.clear();
 }
 function clear(){
   releaseOutput();
   if(output)for(const n of lamps)write(output,lamp(n,0));
   for(let i=0;i<128;++i)for(let bit=0;bit<8;++bit)if(old[i]&(1<<bit))write(notes,[128+bit,i,0]);
   old.fill(0);output=notes=led=null;
   for(const port of inputs)port.onmidimessage=null;
   inputs=[];
 }
 function apply(){
   clear();reset();
   const selected=ids.map((k,i)=>(i<2?access.inputs:access.outputs).get($(k).value));
   const [key,panel,light,external]=selected;
   const additional=extra.map(e=>access.inputs.get(e.select.value));
   const bound=[key,panel,...additional].filter(Boolean);
   if(new Set(bound).size!==bound.length||light&&light===external){
     $('midiStatus').textContent='Choose a different port for each input and separate outputs for LEDs and MIDI.';return;
   }
   for(const [i,p] of [key,panel].entries())if(p){
     inputs.push(p);
     p.onmidimessage=e=>{
       const [s,n,v]=e.data;
       if(e.data.length!==3||![128,144,176].includes(s&240))return;
       const channel=s&15;
       if(!i&&channel>7)return;
       send(i||!channel?i:channel+1,[s,n,v]);
     };
   }
   additional.forEach((port,i)=>{
     if(!port)return;
     inputs.push(port);
     port.onmidimessage=e=>{
       const [s,n,v]=e.data;
       if(e.data.length===3&&[128,144,176].includes(s&240))extra[i].receive(s,n,v);
       else if(options.direct&&(
         e.data.length===3&&([160,224].includes(s&240)||s===242)||
         e.data.length===2&&[192,208].includes(s&240)||
         e.data.length===1&&[248,250,251,252].includes(s)
       ))extra[i].receive(s,n??0,v??0);
     };
   });
   output=light;notes=external;
   $('midiStatus').textContent=extra.length||!apc?inputs.length+' input ports connected. Choose a separate port for each device.':key&&panel&&light?'APC connected · keys, controls and LEDs.':'Select the keyboard and panel ports separately. LED feedback uses the panel output.';
 }
 function refresh(initial=false){
   let changed=initial;
   [...ids.map($),...extra.map(e=>e.select)].forEach((select,i)=>{
     const last=select.value;
     const list=[...(i<2||i>=4?access.inputs:access.outputs).values()].filter(p=>p.state==='connected');
     const matches=list.filter(p=>/APC.*(25|key)/i.test(p.name));
     const isPanel=p=>/(port|midiin|midiout|midi|key\s*25\s*mk2)\s*[-:( ]*2\b|control|daw/i.test(p.name);
     const panel=matches.find(isPanel)||matches[1];
     const chosen=!apc||i>=4?null:i===0?matches.find(p=>p!==panel):i===3?null:panel;
     select.replaceChildren(new Option('Off',''),...list.map(p=>new Option(p.name,p.id)));
     select.value=(initial?chosen?.id:list.find(p=>p.id===last)?.id)||'';
     if(last!==select.value)changed=true;
     select.onchange=apply;
   });
   if(changed)apply();
 }
 function disconnect(){
   if(access)access.onstatechange=null;
   clear();access=null;
   $('ports').hidden=true;$('midi').textContent=connect;
 }
 $('midi').onclick=async()=>{
   if(access){
     disconnect();reset();return;
   }
   if(!navigator.requestMIDIAccess)return report('Web MIDI is unavailable. Use the simulator or a browser with Web MIDI.');
   try{
     const permission=await navigator.requestMIDIAccess({sysex:false});
     if(disposed||access)return;
     access=permission;$('ports').hidden=false;
     $('midi').textContent='Release MIDI';
     refresh(true);
     const devices=()=>JSON.stringify([access.inputs,access.outputs].map(map=>[...map.values()].filter(p=>p.state==='connected').map(p=>p.id)));
     let known=devices();
     access.onstatechange=()=>{const current=devices();if(current!==known){known=current;refresh()}};
   }catch(e){report(e.message)}
 };
 function feedback(m,d,v){
   if(output){
     for(const i of lamps)if(led?.[i]!==m[i])write(output,lamp(i,m[i]));
     led=m.slice();
   }
   if(notes){
     for(let i=0;i<128;++i)if(old[i]!==d[i]){
       for(let bit=0;bit<8;++bit)if((old[i]^d[i])&(1<<bit)){
         const on=d[i]&(1<<bit);
         write(notes,[(on?144:128)+bit,i,on?v[i]:0]);
       }
       old[i]=d[i];
     }
   }
 }
 return {feedback,clear,sendMidi,releaseOutput,connected:()=>!!access,dispose(){disposed=true;disconnect()}};

}
