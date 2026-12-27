// Read-only, 16-step reduction of the R188 and R189 hypotheses.
// Tracks layout after Namir Sayed-Ahmad Baraza (MIT, see TOOLS-LICENSE).
export function phrase(bytes,block=0){
  const u32=i=>new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength).getUint32(i,true);
  const magic=String.fromCharCode(...bytes.slice(0,4));
  const rhythm=magic==='RUSE';
  if(bytes.length!==(rhythm?169092:160780)||(!rhythm&&magic!=='USER')||u32(4)!==bytes.length||
     (rhythm?u32(8)!==0||![1,2,4,12,13].includes(u32(12)):u32(8)>1||u32(12)>13))
    throw Error('Unfamiliar session header or size');
  if(!Number.isInteger(block)||block<0||block>63||(!rhythm&&block>=16&&block<48))
    throw Error('Choose a pitched Tracks block (0–15 or 48–63) or Rhythm block 0–63');
  const start=rhythm?740+2600*block:block<16?740+3240*block:0x1a5fc-896+3240*(block-48);
  const notes=[],velocity=[];
  for(let i=0;i<16;i++){
    const offset=start+i*(rhythm?8:28);
    const mask=bytes[offset+(rhythm?2:0)];
    if(mask>63)throw Error('Unknown hit mask');
    const pos=rhythm?offset:offset+4+4*(31-Math.clz32(mask&-mask));
    const pitch=mask?bytes[pos]:null;
    const v=mask?bytes[pos+3]:96;
    if(pitch>127||v<1||v>127)throw Error('Unknown active pitch or velocity');
    notes.push(pitch);velocity.push(v);
  }
  return {model:rhythm?'Rhythm':'Tracks',notes,velocity};
}
