import {lamp,lamps} from './io.js';
// Match port identity, never map a control note to a musical key by pitch alone.
export function ports($,send,report){
 let access,output,notes,old=new Uint8Array(128),led,inputs=[];
 const ids=['keys','panel','lights','notes'];
 function write(port,message){
   if(port?.state==='connected')try{port.send(message)}catch(e){report(e.message)}
 }
 function clear(){
   if(output)for(const n of lamps)write(output,lamp(n,0));
   for(let i=0;i<128;++i)for(let bit=0;bit<8;++bit)if(old[i]&(1<<bit))write(notes,[128+bit,i,0]);
   old.fill(0);output=notes=led=null;
   for(const port of inputs)port.onmidimessage=null;
   inputs=[];
 }
 function apply(){
   clear();send(1,[144,81,127]);
   const selected=ids.map((k,i)=>(i<2?access.inputs:access.outputs).get($(k).value));
   const [key,panel,light,external]=selected;
   if(key&&key===panel||light&&light===external){
     $('midiStatus').textContent='Use different ports for keys and panel, and separate outputs for LEDs and MIDI.';return;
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
   output=light;notes=external;
   $('midiStatus').textContent=key&&panel&&light?'APC connected · keys, controls and LEDs.':'Select the keyboard and panel ports separately. LED feedback uses the panel output.';
 }
 function refresh(initial=false){
   ids.forEach((id,i)=>{
     const select=$(id),last=select.value;
     const list=[...(i<2?access.inputs:access.outputs).values()].filter(p=>p.state==='connected');
     const matches=list.filter(p=>/APC.*(25|key)/i.test(p.name));
     const isPanel=p=>/(port|midiin|midiout|midi|key\s*25\s*mk2)\s*[-:( ]*2\b|control|daw/i.test(p.name);
     const panel=matches.find(isPanel)||matches[1];
     const chosen=i===0?matches.find(p=>p!==panel):i===3?null:panel;
     select.replaceChildren(new Option('Off',''),...list.map(p=>new Option(p.name,p.id)));
     select.value=(initial?chosen?.id:list.find(p=>p.id===last)?.id)||'';
     select.onchange=apply;
   });
   apply();
 }
 $('midi').onclick=async()=>{
   if(access){
     access.onstatechange=null;clear();access=null;send(1,[144,81,127]);$('ports').hidden=true;$('midi').textContent='Connect APC';return;
   }
   if(!navigator.requestMIDIAccess)return report('Web MIDI is unavailable. Use the simulator or a browser with Web MIDI.');
   try{
     access=await navigator.requestMIDIAccess({sysex:false});$('ports').hidden=false;
     $('midi').textContent='Release MIDI';
     refresh(true);access.onstatechange=e=>{if(e.port?.state==='disconnected'||e.port?.connection==='closed')refresh()};
   }catch(e){report(e.message)}
 };
 function feedback(m,d,v){
   if(output){
     for(const i of lamps)if(led?.[i]!==m[i])write(output,lamp(i,m[i]));
     led=m;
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
 return {feedback,clear};
}
