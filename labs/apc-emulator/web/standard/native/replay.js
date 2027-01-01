// Isolate untrusted WASM from the page. A failed or slow render can be terminated.
import {makeReference,samples,OP} from './protocol.js';

self.onmessage=async({data:{bin,format,files,commands,media}})=>{
  try{
    const ref=await makeReference(bin,format,files,media);
    const calls=[];
    function invoke(op,code=0,value=0){
      const result=ref.call(op,code,value);
      if(result.rc!==0)throw Error(Object.keys(OP).find(key=>OP[key]===op)+' returned '+result.rc);
      calls.push({op,code,value,result});
    }
    invoke(OP.init);
    invoke(OP.service);
    for(const [code,value] of commands)invoke(OP.command,code,value);
    const scene=media&&new DataView(media.buffer,media.byteOffset).getUint32(0,true)===0x3153434d;
    const count=scene?Math.ceil(new DataView(media.buffer,media.byteOffset).getUint32(12,true)/32):750;
    if(count<1||count>90000)throw Error("Invalid scene length.");
    const audio=new Float32Array(count*32);
    let first;
    const burst=ref.blocks(count,(bytes,index,result,second)=>{
      if(!index)first={...result,second};
      const data=samples(bytes,format);
      for(let j=0;j<32;j++){
        const s=format==='q15'?data[j]/32768:data[j];
        if(!Number.isFinite(s))throw Error('Non-finite audio at sample '+(index*32+j));
        audio[index*32+j]=s;
      }
    });
    invoke(OP.stop);
    self.postMessage({calls,audio,count,burst,first},[audio.buffer]);
  }catch(error){self.postMessage({error:error.message})}
};
