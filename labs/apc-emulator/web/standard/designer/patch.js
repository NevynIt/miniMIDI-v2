// Recreate the same instrument, endpoints and test commands on the bench and in the editor.
// This is an editable rack. The short note sequence is separate from the user's song.
export function testPatch(m,key){
 const rack=patch(m,key);
 const commands=key==='apc'||key==='apcMk2'?'12 100':'48 104\n67 98'+(key==='cc'?'\n129 4':'');
 return {rack,commands,loopback:key==='tdmAudio'||key==='tdmMidi'};
}
function patch(m,key){
 const r=m.blank(key), add=name=>m.add(r,name),wire=(a,k,b,h)=>m.wire(r,a.id,k,b.id,h);
 const t=m.types[key],target=add(key);
 const input=()=>add('midiIn'),output=()=>add('midiOut');
 if(key==='channelDemux'||key==='channelMux'){
   const mux=key==='channelMux'?target:add('channelMux'),demux=key==='channelDemux'?target:add('channelDemux');
   const split=add('split');
   wire(input(),'out',split,'in');
   wire(split,'low',mux,'a');wire(split,'high',mux,'b');
   wire(mux,'out',demux,'in');
   if(key==='channelDemux')Object.assign(demux.values,{channelA:2,channelB:1});
   wire(demux,'a',output(),'in');wire(demux,'b',output(),'in');
   return r;
 }
 if(key==='cc'||t.group==='Parameters'){
   if(key!=='cc')Object.assign(target.values,{a:3,b:2});
   const shift=add('transpose');
   wire(input(),'out',shift,'in');wire(target,'value',shift,'semitones');
   wire(shift,'out',output(),'in');
   return r;
 }
 if(key==='audioMux'||key==='audioDemux'){
   const mux=key==='audioMux'?target:add('audioMux'),demux=key==='audioDemux'?target:add('audioDemux');
   wire(add('audioIn'),'out',mux,'a');wire(add('audioIn'),'out',mux,'b');
   wire(mux,'out',demux,'in');wire(demux,'a',add('audioOut'),'in');wire(demux,'b',add('audioOut'),'in');
   return r;
 }
 if(key==='analysis')target.values.threshold=1;
 for(const [pin,type] of Object.entries(t.inputs)){
   if(pin==='feedback'||type==='command'||type==='parameter')continue;
   if(type==='midi')wire(input(),'out',target,pin);
   if(type==='audio')wire(add('audioIn'),'out',target,pin);
 }
 for(const [pin,type] of Object.entries(t.outputs)){
   if(type==='midi')wire(target,pin,output(),'in');
   if(type==='audio')wire(target,pin,add('audioOut'),'in');
 }
 return r;
}
