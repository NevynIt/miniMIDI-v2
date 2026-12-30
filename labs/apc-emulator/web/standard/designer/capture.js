// Read the first device output through MM2. Serial transfer time is outside the block timer.
import {OP,crc32,samples} from '../native/protocol.js';

export async function capture(board,format,commands,expected,progress=()=>{}){
 if(board.board.live||!board.board.installed)throw Error('An idle installed MM2 group is required.');
 const n=expected.block;
 if(!Number.isInteger(n)||n<1||n>90000)throw Error('Invalid capture length.');
 const audio=new Float32Array(32*n);
 let crc=0,peak=0,total=0,late=0;
 const call=async(...args)=>{
   const response=await board.call(...args);
   if(response.rc!==0)throw Error('Device call failed · '+response.rc);
   return response;
 };
 await call(OP.init);
 try{
   await call(OP.service);
   for(const [code,value] of commands)await call(OP.command,code,value);
   for(let b=0;b<n;b++){
     if(!(b%32))progress(b,n);
     const result=await call(OP.process);
     if(result.block!==b+1)throw Error('Out-of-order device block.');
     crc=crc32(result.bytes,crc);
     total+=result.us;peak=Math.max(peak,result.us);
     if(result.us>=667)late++;
     const frame=samples(result.bytes,format);
     for(let i=0;i<32;i++)audio[32*b+i]=format==='q15'?frame[i]/32768:frame[i];
   }
   if(expected.crc!==crc)throw Error('Captured audio or MIDI differs from the browser replay.');
   return {audio,crc,block:n,total,peak,late};
 }finally{if(board.board.live)await call(OP.stop)}
}

export function monoWav(audio){
 const bytes=new Uint8Array(44+audio.length*2);
 const d=new DataView(bytes.buffer);
 const text=(pos,str)=>bytes.set(new TextEncoder().encode(str),pos);
 const u16=(pos,v)=>d.setUint16(pos,v,true),u32=(pos,v)=>d.setUint32(pos,v,true);
 text(0,'RIFF');u32(4,bytes.length-8);text(8,'WAVEfmt ');
 u32(16,16);u16(20,1);u16(22,1);u32(24,48000);u32(28,96000);u16(32,2);u16(34,16);
 text(36,'data');u32(40,audio.length*2);
 for(let i=0;i<audio.length;i++)d.setInt16(44+2*i,Math.max(-32768,Math.min(32767,Math.round(audio[i]*32768))),true);
 return bytes;
}
