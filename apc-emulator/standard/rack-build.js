// Run the compiler in a dedicated worker. Only virtual files are visible to clang.
'use strict';
import './rack-sdk.js?v=planner-7';
const address=0x20010000;
function image(elf){
  const dv=new DataView(elf.buffer,elf.byteOffset,elf.byteLength);
  const u32=i=>dv.getUint32(i,true),u16=i=>dv.getUint16(i,true);
  const entry=u32(24),segments=[];
  if(u32(0)!==0x464c457f||u16(18)!==40||!(entry&1)) throw Error('Expected Arm ELF and a Thumb rack_process entry.');
  let size=0,code=0,data=0,zero=0;
  for(let i=0;i<u16(44);i++){
    const p=u32(28)+i*u16(42);
    if(u32(p)!==1) continue;
    const at=u32(p+8)-address,len=u32(p+16),space=u32(p+20),start=u32(p+4);
    if(at<0||space<len||at+space>65536||start+len>elf.length) throw Error('Module does not fit the 64 KiB study link region.');
    const flags=u32(p+24);
    if(flags&1) code+=len;
    else if(flags&2) data+=len;
    zero+=space-len;
    segments.push({at,data:elf.slice(start,start+len)});size=Math.max(size,at+space);
  }
  if(!size||entry<address||entry>=address+size) throw Error('Missing rack_process entry in the load image.');
  const bin=new Uint8Array(size);
  for(const s of segments) bin.set(s.data,s.at);
  return {bin,entry,address,footprint:{bytes:size,code,data,zero}};
}
// Count decoded Thumb instructions. A literal pool or padding directive is not a job.
function timing(listing){
  const ops=[],loops=[];
  let fn='';
  for(const line of listing.split('\n')){
    const label=line.match(/^[\da-f]+ <(.+)>:$/i);
    if(label){fn=label[1];continue}
    if(/\s\.(?:word|short|byte|long)\b/.test(line)) continue;
    const match=line.match(/^\s*([\da-f]+):\s+([a-z][\w.]*)\s*(.*)$/i);
    if(!match) continue;
    const [,address,op,args]=match;
    if(/^b(?:ne|hs)?(?:\.\w+)?$/.test(op)){
      const target=args.match(/^0x([\da-f]+)/i);
      const start=target?ops.findIndex(x=>x.pc===parseInt(target[1],16)):-1;
      // The software divider shifts up to 31 times, then tests up to 32 bits.
      if(start>=0&&fn==='__aeabi_uidiv'&&(op==='bhs'||op==='bne')){
        loops.push({start,end:ops.length,size:ops.length-start+1,repeat:op==='bhs'?31:32});
      }else if(start>=0&&op!=='bhs'){
        // Clang can use byte offsets into Window, e.g. 64..191 for MIDI.
        // Only expand a known trip count with a constant initializer and stride.
        const body=ops.slice(start),cmp=body.findLast(x=>/^cmp/.test(x.op));
        const limit=cmp?.args.match(/^(\w+),\s*#(0x[0-9a-f]+|\d+)/i);
        if(limit&&(op.startsWith('bne')||body.some(x=>/^(popeq|bxeq|beq)/.test(x.op)))){
          const reg=limit[1],writes=x=>x.args.split(',')[0]===reg;
          const init=ops.slice(0,start).findLast(writes);
          const add=body.findLast(x=>writes(x)&&/^adds?(?:\.|$)/.test(x.op));
          const imm=x=>Number(x?.args.match(/#(0x[0-9a-f]+|\d+)$/i)?.[1]);
          const repeat=(Number(limit[2])-imm(init))/imm(add);
          if(init?.op.startsWith('mov')&&[32,128].includes(repeat)&&(!loops.length||loops.at(-1).end<start))
            loops.push({start,end:ops.length,size:body.length+1,repeat});
        }
      }
    }
    ops.push({pc:parseInt(address,16),op,args,fn,repeat:1});
  }
  if(!ops.length) throw Error('Disassembler returned no instructions.');
  for(const loop of loops) for(let i=loop.start;i<=loop.end;i++) ops[i].repeat=loop.repeat;
  // Charge the linked M0+ helpers per invocation, including calls inside a frame loop.
  const cost=new Map(),calls=new Map();
  for(const x of ops){
    cost.set(x.fn,(cost.get(x.fn)||0)+x.repeat);
    const dest=x.args.match(/<(__aeabi_(?:u?idiv|lmul))>/)?.[1];
    if(dest&&x.op==='bl'&&x.fn!=='__aeabi_idiv') calls.set(dest,(calls.get(dest)||0)+x.repeat);
  }
  if(calls.has('__aeabi_idiv'))
    calls.set('__aeabi_uidiv',(calls.get('__aeabi_uidiv')||0)+calls.get('__aeabi_idiv'));
  let weighted=0;
  for(const [name,n] of cost) weighted+=n*(calls.get(name)||1);
  return {count:ops.length,loops,weighted};
}
// Thumb v6-M has no integer divide or widening multiply. These freestanding
// helpers are compiled for the same core, once per batch. Only used sections link.
const arithmetic=`
using u32=unsigned;
using u64=unsigned long long;
extern "C" u32 __aeabi_uidiv(u32 n,u32 d){
  if(!d) return 0;
  u32 bit=1, q=0;
  while(d<=(n>>1)){ d<<=1; bit<<=1; }
  while(bit){
    if(n>=d){ n-=d; q|=bit; }
    d>>=1; bit>>=1;
  }
  return q;
}
extern "C" int __aeabi_idiv(int a,int b){
  u32 x=a,y=b;
  u32 q=__aeabi_uidiv(a<0?0u-x:x,b<0?0u-y:y);
  return int((a<0)!=(b<0)?0u-q:q);
}
extern "C" u64 __aeabi_lmul(u64 a,u64 b){
  u32 x=a, y=b, x0=x&65535, x1=x>>16, y0=y&65535, y1=y>>16;
  u32 mid=x1*y0+((x0*y0)>>16);
  u32 high=x1*y1+(mid>>16)+(((mid&65535)+x0*y1)>>16);
  high+=u32(a>>32)*y+x*u32(b>>32);
  return (u64(high)<<32)|u32(x*y);
}
`;
const targets={
  rp2040:{cpu:'cortex-m0plus',triple:'thumbv6m-none-eabi'},
  rp2350:{cpu:'cortex-m33',triple:'thumbv8m.main-none-eabi'},
  wasm32:{triple:'wasm32-unknown-unknown'}
};
export async function makeCompiler(ctx,target,stderr){
  if(!Object.hasOwn(targets,target)) throw Error('Unknown compilation target.');
  await ctx.writeFile('minimidi.hpp',globalThis.miniMidiHeader);
  const {cpu,triple}=targets[target];
  const arch=cpu?['--target=arm-none-eabi','-mcpu='+cpu,'-mthumb','-mfloat-abi=soft']:['--target='+triple];
  async function object(text,name,extra=[]){
    await ctx.writeFile(name+'.cpp',text);
    if(await ctx.clang(['clang++',...arch,'-std=c++17','-Os','-ffreestanding','-fno-exceptions',
      '-fno-rtti','-nostdinc','-I.',...extra,'-c',name+'.cpp','-o',name+'.o'],{stderr})) throw Error('Compile failed.');
  }
  if(target==='rp2040') await object(arithmetic,'arithmetic',['-ffunction-sections']);
  return async(text,prefix)=>{
    await object(text,prefix);
    const obj=prefix+'.o',file=prefix+(cpu?'.elf':'.wasm');
    const link=cpu?['ld.lld','--nmagic','-Ttext=0x20010000','--entry=rack_process']:
      ['wasm-ld','--no-entry','--export=rack_process','--export-memory','--export=__heap_base',
       '--initial-memory=131072','--max-memory=131072'];
    link.push('--fatal-warnings','-o',file,obj);
    if(target==='rp2040') link.push('--gc-sections','arithmetic.o');
    if(await ctx.exec(link,{stderr})) throw Error('Link failed.');
    const o=await ctx.readFile(obj),linked=await ctx.readFile(file);
    let listing='';
    const stdout=b=>{if(b) listing+=new TextDecoder().decode(b)};
    const flags=cpu?['--section=.text','--mcpu='+cpu,'--triple='+triple]:[];
    if(await ctx.exec(['llvm-objdump','-d','--no-show-raw-insn',...flags,file],{stdout,stderr}))
      throw Error('Cannot read the linked code.');
    if(cpu) return {o,elf:linked,...image(linked),listing,stats:timing(listing)};
    const mod=await WebAssembly.compile(linked);
    const names=WebAssembly.Module.exports(mod);
    if(WebAssembly.Module.imports(mod).length||!names.some(e=>e.name==='rack_process'&&e.kind==='function'))
      throw Error('Expected a standalone WASM module with a rack_process function.');
    const count=listing.match(/^\s*[\da-f]+:\s+[a-z]/gmi)?.length||0;
    return {o,wasm:linked,listing,stats:{count}};
  };
}

// A test block uses its own worker, a fresh memory and the same Call layout as
// the study kernels. No imports, host devices or connection to live playback.
export async function testBlock(wasm,params,module='',repeat=false){
  const {instance}=await WebAssembly.instantiate(wasm,{});
  const {memory,rack_process,__heap_base}=instance.exports;
  const call=__heap_base.value,first=call+36,second=first+196,out=second+196,other=out+196,state=other+196;
  new Int32Array(memory.buffer,call,9).set([first,second,out,other,...params,state]);
  for(const ptr of [first,second]){
    const audio=new Int16Array(memory.buffer,ptr,32);
    for(let i=0;i<32;i++) audio[i]=i*1024-16384;
    const data=new Uint8Array(memory.buffer,ptr+64,128);
    if(module==='audioDemux') new Int16Array(memory.buffer,ptr+64,32).set(audio.map(v=>v/2));
    else data[module==='apc'||module==='apcMk2'?24:60]=100;
    new Int32Array(memory.buffer,ptr+192,1)[0]=1024;
  }
  function read(ptr){
    const data=new Uint8Array(memory.buffer,ptr+64,128);
    const result={peak:Math.max(...Array.from(new Int16Array(memory.buffer,ptr,32),Math.abs)),
      notes:data.reduce((s,v)=>s+Number(v>0),0),
      firstKey:data.findIndex(v=>v>0),
      value:new Int32Array(memory.buffer,ptr+192,1)[0]};
    if(ptr===out&&module==='audioMux') result.right=Math.max(...Array.from(new Int16Array(memory.buffer,ptr+64,32),Math.abs));
    if(ptr===out&&module==='oled') result.line=new TextDecoder().decode(data.subarray(0,5));
    return result;
  }
  rack_process(call);
  const firstOutput=read(out);
  if(!repeat) return [firstOutput,read(other)];
  rack_process(call);
  return [firstOutput,read(out)];
}
if(typeof self!=='undefined') self.onmessage=async({data})=>{
  const decode=new TextDecoder();
  let log='';
  const stderr=chunk=>{if(chunk&&log.length<16000)log+=decode.decode(chunk,{stream:true})};
  try{
    if(data.test){
      const windows=await testBlock(data.test,data.params,data.module);
      postMessage({windows,done:true});
      return;
    }
    // An already open M33-only planner can still start a worker after an update.
    const {target='rp2350'}=data;
    const {createSession,setAssetLoader}=await import('./toolchain/bundle.js');
    setAssetLoader(async name=>{
      if(name.endsWith('.tar')) return new Uint8Array(1024);
      const prefix=target==='wasm32'&&name==='llvm.core.wasm'?'wasm32-':'';
      const response=await fetch('./toolchain/'+prefix+name+'.gz');
      if(!response.ok) throw Error('Compiler asset unavailable: '+name);
      const bytes=await response.arrayBuffer();
      return new Uint8Array(bytes)[0]===31?new Response(new Blob([bytes]).stream().pipeThrough(
        new DecompressionStream('gzip')),{headers:{'content-type':'application/wasm'}}):new Uint8Array(bytes);
    });
    const compile=await makeCompiler(createSession(),target,stderr);
    if(data.items){
      const reports=[],seen=new Map();
      for(const [i,item] of data.items.entries()){
        postMessage({log:'Analysing '+(i+1)+' / '+data.items.length+' · '+item.id});
        if(!seen.has(item.text)){
          const {stats,footprint}=await compile(item.text,'kernel'+i);
          seen.set(item.text,{...stats,footprint});
        }
        reports.push({id:item.id,module:item.module,...seen.get(item.text)});
      }
      postMessage({reports,done:true});
      return;
    }
    const result=await compile(typeof data==='string'?data:data.text,'kernel');
    if(data.example){
      const {params,repeat}=data.example;
      const outputs=await testBlock(result.wasm,params,'',repeat);
      postMessage({example:repeat?outputs:outputs.slice(0,1),done:true});
      return;
    }
    const {entry,o,elf,bin,stats}=result;
    if(result.wasm){
      log+='WebAssembly build complete\n\nwasm32 · validated\nNo imports\nExports: memory, rack_process, __heap_base\n\n'+
        o.length+' B relocatable object\n'+result.wasm.length+' B linked module\n'+stats.count+' static WASM instructions';
    }else log+='Arm build complete\n\n'+(target==='rp2040'?'RP2040 · Cortex-M0+':'RP2350 · Cortex-M33')+' · Thumb\nrack_process @ 0x'+entry.toString(16)+'\n\n'+
      o.length+' B relocatable object\n'+elf.length+' B linked ELF\n'+bin.length+' B load image\n\n'+
      stats.count+' static instructions\n'+stats.weighted+' estimated per call\n'+
      (result.listing.includes('<__aeabi_uidiv>')?'Software divide uses a conservative 32-bit estimate.\n':'')+
      '\nDevice execution pending.';
    postMessage({log,...result,done:true});
  }catch(e){
    if(/file not found/.test(log)) log+='\nThe compiler provides only #include "minimidi.hpp". See the module guide for available helpers.\n';
    postMessage({done:true,log:log+'\n'+e.message});
  }
};
