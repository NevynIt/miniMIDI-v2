import {OP,compare} from './protocol.js';

export function parseCommands(text){
  if(typeof text!=='string')throw Error('Expected command text.');
  const lines=text.split('\n').map(l=>l.trim()).filter(Boolean);
  if(lines.length>64)throw Error('Choose up to 64 commands.');
  return lines.map(line=>{
    const pair=line.split(/\s+/).map(Number);
    if(pair.length!==2||pair.some(n=>(n|0)!==n))throw Error('Each command needs two signed 32-bit integers.');
    return pair;
  });
}

export function preview(bin,format,files,commands,media=null){
  return new Promise((resolve,reject)=>{
    const worker=new Worker(new URL('replay.js',import.meta.url),{type:'module'});
    function done(result){
      clearTimeout(timer);
      worker.terminate();
      if(result.error)reject(Error(result.error));else resolve(result);
    }
    const timer=setTimeout(()=>done({error:'Preview timed out.'}),media?60000:5000);
    worker.onerror=e=>done({error:e.message||'Unable to start the preview.'});
    worker.onmessage=e=>done(e.data);
    worker.postMessage({bin,format,files,commands,media});
  });
}

// Never issue a stop for an unrelated running group. Load requires an idle receiver.
export async function testGroup(connection,arm,files,expected,progress){
  await connection.load(arm,arm.format,files,progress);
  let burst;
  try{
    for(const {op,code,value,result} of expected.calls){
      if(op===OP.stop){
        burst=await connection.blocks(expected.count);
        if(burst.block!==expected.burst.block||burst.crc!==expected.burst.crc)
          throw Error('Digital audio or MIDI differs from the WebAssembly run.');
      }
      const actual=await connection.call(op,code,value);
      if(!compare(actual,result))throw Error('Receiver differs at '+Object.keys(OP).find(k=>OP[k]===op)+' (code '+actual.rc+').');
    }
    return burst;
  }finally{
    if(connection.board?.live)await connection.call(OP.stop);
  }
}
