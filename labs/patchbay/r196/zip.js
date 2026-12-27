// Read selected members only. Names are display strings, never paths to write.
function archive(bytes) {
  const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.length)
  const u=i=>view.getUint32(i,true), s=i=>view.getUint16(i,true)
  const check=x=>{if(!x)throw Error('Damaged, encrypted or unsupported ZIP')}
  let end=bytes.length-22
  while(end>=Math.max(0,bytes.length-65557)&&u(end)!==0x06054b50)end--
  check(end>=0&&u(end)===0x06054b50&&!u(end+4)&&s(end+10)<=8192)
  const entries=[]
  let pos=u(end+16)
  for(let n=0;n<s(end+10);n++){
    check(u(pos)===0x02014b50)
    const name=new TextDecoder().decode(bytes.subarray(pos+46,pos+46+s(pos+28)))
    const size=u(pos+24), count=u(pos+20), crc=u(pos+16), start=u(pos+42), method=s(pos+10), flags=s(pos+8)
    pos+=46+s(pos+28)+s(pos+30)+s(pos+32)
    check(pos<=end)
    if(name.split("/").pop().startsWith("._")||!/\.nc[sg]$/i.test(name))continue
    entries.push({name,read:async()=>{
      check(!(flags&1)&&[0,8].includes(method)&&count<=200000&&size<=169092&&u(start)===0x04034b50)
      const off=start+30+s(start+26)+s(start+28)
      check(off+count<=u(end+16))
      let stream=new Blob([bytes.subarray(off,off+count)]).stream()
      if(method)stream=stream.pipeThrough(new DecompressionStream('deflate-raw'))
      const out=new Uint8Array(size), reader=stream.getReader()
      let i=0,h=-1
      while(true){
        const {value,done}=await reader.read()
        if(done)break
        if(i+value.length>size){await reader.cancel();check(false)}
        out.set(value,i); i+=value.length
        for(const x of value){
          h^=x
          for(let k=0;k<8;k++)h=(h>>>1)^((h&1)?0xedb88320:0)
        }
      }
      check(i===size&&(~h>>>0)===crc)
      return out
    }})
  }
  return entries
}
if(typeof module!=='undefined') module.exports=archive
