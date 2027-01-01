// Both players consume the very same four-byte events. No UI logic here.
import {ABI,OP,Connection,hex} from '../native/protocol.js';
export const frames=512, rate=48000;
function check(ok,text){if(!ok)throw Error(text)}
export async function simulator(bytes){
 const {instance:{exports:{memory,mm_run,mm_panel,__heap_base}}}=await WebAssembly.instantiate(bytes,{});
 const run=mm_panel??mm_run;
 const start=__heap_base.value;
 const mem=new Uint8Array(memory.buffer,start,5960),words=new Int32Array(memory.buffer,start,1490);
 function call(op,code=0,value=0){
   words[2]=op;words[4]=code;words[5]=value;
   check(!run(start),'Instrument rejected the MIDI event.');
 }
 mem.fill(0);words[0]=ABI;words[1]=1;
 call(OP.init);call(OP.service);
 call(OP.command,0x415043);
 check(words[6]===0x41504331,'This project does not implement the APC instrument protocol.');
 // Allow another MM2 group to consume the instrument's MIDI output at
 // its native 32-frame boundary. These views expire on the next block.
 const feedback={audio:new Int16Array(memory.buffer,start+192,32),panel:mem.subarray(576,704),destinations:mem.subarray(704,832),velocity:mem.subarray(448,576)};
 function block(events){
   if(events)for(let i=0;i<events.length;i+=4)
     call(OP.command,(events[i]<<16)|(events[i+1]<<8)|events[i+2],events[i+3]);
   call(OP.process);words[3]++;
   return feedback;
 }
 return {name:'Browser · WASM',block,
   tick(events){
     const bytes=new Uint8Array(1416);
     bytes.set([65,80,67,49]);
     for(let n=0;n<16;n++){
       block(n?null:events);
       bytes.set(mem.subarray(192,256),392+n*64);
     }
     bytes.set(mem.subarray(576,832),8);
     bytes.set(mem.subarray(448,576),264);
     return bytes;
   },
   async close(){call(OP.stop)}
 };
}
export async function pico(port){
 const link=new Connection(port);
 const {target,live}=await link.open();
 let active=false;
 try{
   check(!live,'Close the other active MM2 session first.');
   check(await link.ask('panel')==='APC1 48000 512','Install the APC instrument UF2 for your Pico.');
   active=true;
 }catch(e){await link.close();throw e}
 const encoder=new TextEncoder();
 return {name:'USB · '+target.toUpperCase(),
   async tick(events){
     const packet=new Uint8Array(1416);
     const timeout=setTimeout(()=>link.reader.cancel().catch(()=>{}),1600);
     try{
       check(events.length<=240&&!(events.length%4),'Invalid MIDI block.');
       await link.writer.write(encoder.encode('tick '+hex(events)+'\n'));
       let at=0;
       while(at<packet.length){
         const {done,value}=await link.reader.read();
         check(!done,'USB stream stopped. Reconnect your Pico.');
         packet.set(value,at); at+=value.length;
         if(at>=4)check(new DataView(packet.buffer).getUint32(0)===0x41504331,'Check the APC instrument firmware.');
       }
       return packet;
     }catch(e){active=false;throw e}
     finally{clearTimeout(timeout)}
   },
   async close(){try{if(active)await link.ok('quiet')}finally{await link.close()}}
 };
}
export const lamps=[...Array.from({length:40},(_,i)=>i),64,65,66,67,68,69,70,71,82,83,84,85,86,91,93];
export function lamp(n,v){
 return [n<40&&v&128?0x96:0x90,n,v&127];
}
