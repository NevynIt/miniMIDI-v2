// Same transport code for a browser serial port and the private bench replay.
import {ABI,previewPlacement} from './group.js';
export {ABI};
export const FORMAT={q15:1,f32:2,f16:3};
export const OP={init:1,service:2,command:3,process:4,stop:5};
const hx=n=>(n>>>0).toString(16);
export const hex=bytes=>Array.from(bytes,b=>b.toString(16).padStart(2,'0')).join('');
export function fromHex(text){
  if(typeof text!=='string'||text.length%2||/[^a-f0-9]/.test(text)) throw Error('Invalid byte string.');
  return Uint8Array.from(text.match(/../g)||[],s=>parseInt(s,16));
}
export function crc32(bytes,prev=0){
  let x=~prev;
  for(const byte of bytes){
    x^=byte;
    for(let i=0;i<8;i++)x=x&1?(x>>>1)^0xedb88320:x>>>1;
  }
  return ~x>>>0;
}
export function ramp(format){
  const u=new Uint8Array(128),d=new DataView(u.buffer);
  for(let i=0;i<32;i++){
    const n=i-16;
    if(format==='q15') d.setInt16(2*i,n*1024,true);
    if(format==='f32') d.setFloat32(4*i,n/32,true);
    if(format==='f16'&&n){
      const p=Math.floor(Math.log2(Math.abs(n)));
      d.setUint16(2*i,(n<0?32768:0)+((p+10)<<10)+1024*(Math.abs(n)/2**p-1),true);
    }
  }
  return u;
}
export function samples(bytes,format){
  const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
  return Array.from({length:32},(_,i)=>{
    if(format==='q15')return d.getInt16(i*2,true);
    if(format==='f32')return d.getFloat32(i*4,true);
    const n=d.getUint16(i*2,true),exp=(n>>10)&31,f=n&1023;
    return (n>=32768?-1:1)*(exp===31?(f?NaN:Infinity):exp?(1024+f)*2**(exp-25):f*2**-24);
  });
}
function ensure(ok,message){if(!ok)throw Error(message)}
export class Connection{
  constructor(port){this.port=port;this.pending='';this.busy=false}
  async open(){
    await this.port.open({baudRate:115200,bufferSize:8192});
    try{
      this.reader=this.port.readable.getReader();
      this.writer=this.port.writable.getWriter();
      return await this.identify();
    }catch(error){await this.close();throw error}
  }
  async close(){
    try{await this.reader?.cancel()}catch{}
    this.reader?.releaseLock();this.writer?.releaseLock();
    this.reader=this.writer=null;
    await this.port.close();
  }
  async ask(cmd,timeoutMs=6500){
    ensure(this.writer&&!this.busy,'Check the connection and wait for the current command.');
    ensure(/^[ -~]{1,575}$/.test(cmd),'Invalid serial command.');
    this.busy=true;
    const timeout=setTimeout(()=>{this.reader?.cancel().catch(()=>{})},timeoutMs);
    try{
      await this.writer.write(new TextEncoder().encode(cmd+'\n'));
      while(!this.pending.includes('\n')){
        const {value,done}=await this.reader.read();
        ensure(!done,'Serial read stopped. Reconnect the receiver.');
        this.pending+=new TextDecoder().decode(value);
        ensure(this.pending.length<=1100,'Unexpected serial frame.');
      }
      const pos=this.pending.indexOf('\n'),line=this.pending.slice(0,pos).trim();
      this.pending=this.pending.slice(pos+1);
      if(line.startsWith('ERR')) throw Error('Receiver · '+line);
      return line;
    }finally{clearTimeout(timeout);this.busy=false}
  }
  async ok(cmd){ensure(await this.ask(cmd)==='OK','Expected an acknowledgement.')}
  async identify(reply){
    reply ??= await this.ask('id');
    const m=/^MM2 (rp2040|rp2350) ([0-9a-f]{16}) ([0-9a-f]{8}) ([01]) ([01])$/i.exec(reply);
    ensure(m&&parseInt(m[3],16)===ABI,'This port needs the miniMIDI MM2 receiver.');
    return this.board={target:m[1],uid:m[2],installed:m[4]==='1',live:m[5]==='1'};
  }
  async upload(command,bytes,progress=()=>{}){
    await this.ok(command);
    try{
      for(let offset=0;offset<bytes.length;offset+=256){
        await this.ok('data '+hx(offset)+' '+hex(bytes.subarray(offset,offset+256)));
        progress(Math.min(offset+256,bytes.length),bytes.length);
      }
      await this.ok('commit '+hx(crc32(bytes)));
    }catch(error){await this.ok('cancel').catch(()=>{});throw error}
  }
  async load(image,format,files=[],progress){
    const {target,base}=image;
    const who=await this.identify();
    ensure(!who.live,'Stop the running group first.');
    ensure(target===who.target,'Rebuild for '+who.target.toUpperCase()+'.');
    ensure(FORMAT[format]&&files.length<=2&&files.every(b=>b.length<=2048),'Check format or file sizes.');
    const dest=image.destination??base;
    ensure(format===image.format,'Image and buffer formats differ.');
    ensure(!image.pool,'Shared racks need the matching performance runtime.');
    const expected=previewPlacement(image,dest);
    this.placement=null;
    await this.ok('cancel');
    await this.upload('group '+target+' '+[ABI,dest,expected.payload.length].map(hx).join(' '),expected.payload,progress);
    const pos=/^P ([0-9a-f]{8}) ([0-9a-f]{8}) (\d+) (\d+) ([0-9a-f]{8})$/.exec(await this.ask('position'));
    ensure(pos&&parseInt(pos[1],16)===dest&&parseInt(pos[2],16)===expected.entry&&
      +pos[3]===image.fixups.length&&parseInt(pos[5],16)===crc32(expected.bin),'Unexpected placement. Group left stopped.');
    this.placement={base:dest,entry:expected.entry,patches:+pos[3],us:+pos[4],crc:pos[5],
      payloadBytes:expected.payload.length,payloadCrc:hx(crc32(expected.payload))};
    for(const [i,b] of files.entries())await this.upload('file '+hx(i)+' '+hx(b.length),b);
    await this.ok('input 0 '+hex(ramp(format)));
    await this.ok('input 2 '+hex(new Uint8Array(new Int32Array([50,0,0,0]).buffer)));
    return this.identify();
  }
  async call(op,code=0,value=0){
    const parts=(await this.ask('call '+[op,code,value].map(hx).join(' '))).split(' ');
    ensure(parts.length===8&&parts[0]==='R'&&parts[7].length===512&&
      parts.slice(1,7).every(n=>/^-?\d+$/.test(n)),'Bad call response.');
    const [rc,status,result,leds,block,us]=parts.slice(1,7).map(Number);
    if(rc===0&&(op===OP.init||op===OP.stop))this.board.live=op===OP.init;
    return {rc,status,result,leds,block,us,bytes:fromHex(parts[7])};
  }
  async blocks(n){
    return this.readBurst(await this.ask('blocks '+hx(n)));
  }
  async preview(){
    return this.readBurst(await this.ask('preview',90000));
  }
  readBurst(reply){
    const m=/^B (\d+) ([0-9a-f]{8}) (\d+) (\d+) (\d+)$/.exec(reply);
    ensure(m,'Bad block report.');
    return {block:+m[1],crc:parseInt(m[2],16),total:+m[3],peak:+m[4],late:+m[5]};
  }
}

export async function makeReference(wasm,format,files=[],media=null){
  const {instance}=await WebAssembly.instantiate(wasm,{});
  const {memory,__heap_base,mm_run}=instance.exports;
  const ptr=__heap_base.value;
  let start=0;
  if(media){
    start=memory.buffer.byteLength;
    memory.grow(Math.ceil(media.length/65536));
    new Uint8Array(memory.buffer,start,media.length).set(media);
  }
  const bytes=new Uint8Array(memory.buffer,ptr,5960);
  const words=new Int32Array(memory.buffer,ptr,1490);
  bytes.fill(0);words[0]=ABI;words[1]=FORMAT[format];words[12]=50;words[11]=start;
  bytes.set(ramp(format),64);
  for(const [i,b] of files.entries()){
    ensure(i<2&&b.length<=2048,'File exceeds its mount.');
    const p=1856+i*2052;words[p/4]=b.length;bytes.set(b,p+4);
  }
  function call(op,code=0,value=0){
    words[2]=op;words[4]=code;words[5]=value;
    if(op===OP.init)words[3]=0;
    const rc=mm_run(ptr);
    if(!rc&&op===OP.process)words[3]++;
    const out=new Uint8Array(256);
    out.set(bytes.subarray(192,320));out.set(bytes.subarray(576,704),128);
    return {rc,status:words[7],result:words[6],leds:words[10]>>>0,block:words[3]>>>0,bytes:out};
  }
  function blocks(n,observe){
    let crc=0,r;
    for(let i=0;i<n;i++){
      r=call(OP.process);ensure(!r.rc,'Reference block failed.');observe?.(r.bytes,i,r,i===0?bytes.slice(704,832):null);crc=crc32(r.bytes,crc);
    }
    return {block:r.block,crc};
  }
  return {call,blocks};
}
export function compare(a,b){
  return ['rc','status','leds','result','block'].every(k=>a[k]===b[k])&&a.bytes.length===b.bytes.length&&a.bytes.every((v,i)=>v===b.bytes[i]);
}
