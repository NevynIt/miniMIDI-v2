// Adapted from NevynIt R197 4f1cd44961e4 (MIT, r203/LICENSE).
// Read session members only. Names are display strings, never paths to write.
function archive(bytes) {
  const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.length);
  const u=i=>view.getUint32(i,true), s=i=>view.getUint16(i,true);
  function check(ok,why='Damaged or incomplete ZIP'){
    if(!ok) throw Error(why);
  }
  let end=bytes.length-22;
  const first=Math.max(0,bytes.length-65557);
  while(end>=first&&(u(end)!==0x06054b50||end+22+s(end+20)!==bytes.length))end--;
  check(end>=first,'Not a complete ZIP. Choose an original download');
  check(!u(end+4)&&s(end+8)===s(end+10),'Split ZIPs are unsupported');
  check(s(end+10)<=2048,'Over 2,048 ZIP entries or ZIP64');
  const directory=u(end+16),entries=[],names=new Set();
  check(directory+u(end+12)===end);
  let pos=directory;
  for(let n=0;n<s(end+10);n++){
    check(pos+46<=end&&u(pos)===0x02014b50);
    const length=s(pos+28),raw=bytes.subarray(pos+46,pos+46+length);
    const size=u(pos+24),count=u(pos+20),crc=u(pos+16),start=u(pos+42);
    const method=s(pos+10),flags=s(pos+8);
    pos+=46+length+s(pos+30)+s(pos+32);
    check(pos<=end&&length<=2048);
    const name=new TextDecoder().decode(raw);
    if(!/\.ncs$/i.test(name)||name.split('/').some(x=>x==='__MACOSX'||x.startsWith('._')))continue;
    check(!names.has(name),'Duplicate session path');
    names.add(name);
    check(entries.length<128,'Over 128 sessions');
    check(!(flags&1)&&[0,8].includes(method),'Encrypted or unsupported ZIP compression');
    check(count<=200000&&size<=200000,'Session exceeds 200 kB');
    check(start+30<=directory&&u(start)===0x04034b50&&s(start+8)===method&&s(start+6)===flags);
    const off=start+30+s(start+26)+s(start+28);
    check(off+count<=directory&&s(start+26)===length&&raw.every((x,i)=>x===bytes[start+30+i]));
    entries.push({name,read:async()=>{
      let stream=new Blob([bytes.subarray(off,off+count)]).stream();
      if(method){
        try{stream=stream.pipeThrough(new DecompressionStream('deflate-raw'))}
        catch{throw Error('Raw deflate unavailable. Use the Pack folder picker')}
      }
      const out=new Uint8Array(size),reader=stream.getReader();
      let i=0,h=-1;
      while(true){
        const {value,done}=await reader.read();
        if(done)break;
        if(i+value.length>size){await reader.cancel();check(false)}
        out.set(value,i);i+=value.length;
        for(const x of value){
          h^=x;
          for(let k=0;k<8;k++)h=(h>>>1)^((h&1)?0xedb88320:0);
        }
      }
      check(i===size&&(~h>>>0)===crc,'Session size or CRC mismatch');
      return out;
    }});
  }
  check(pos===end);
  check(entries.length,'No NCS projects found. Samples and preset banks alone cannot play a sequence');
  return entries.sort((a,b)=>a.name.localeCompare(b.name));
}
