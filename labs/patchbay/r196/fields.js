// Offsets are file-relative. See TOOLS-LICENSE for the Tracks mapping.
function inspect(b,name) {
  const magic=String.fromCharCode(...b.slice(0,4))
  const tracks=magic==='USER', fields=[]
  const raw=(offset,length)=>Array.from(b.subarray(offset,offset+length))
  if (/\.ncg$/i.test(name)) {
    if(b.length!==112) throw Error('Expected 112 bytes in the Grid FX probe')
    return {kind:'Grid candidate',fields:Array.from({length:16},(_,i)=>
      ({offset:7*i,length:7,raw:raw(7*i,7),confidence:'structural only'}))}
  }
  if(!/\.ncs$/i.test(name)||(!tracks&&magic!=='RUSE')||
     b.length!==(tracks?160780:169092)||new DataView(b.buffer,b.byteOffset).getUint32(4,true)!==b.length)
    throw Error('Unfamiliar session or wrong length')
  function add(label,offset,length=1,confidence=tracks?'unofficial':'inferred') {
    const item={label,offset,length,raw:raw(offset,length),confidence}
    fields.push(item)
    return item.raw[0]
  }
  const lanes=[]
  for(let i=0;i<8;i++){
    const j=i<2?i:i-4, drum=tracks&&i>=2&&i<=5
    const base=167190+i*41,d=0x26fbc+(i-2)*11
    const label=tracks?['Synth 1','Synth 2','Drum 1','Drum 2','Drum 3','Drum 4','MIDI 1','MIDI 2'][i]:'Lane '+(i+1)
    const offsets=tracks?[drum?d+1:0x2701c+j,drum?d+6:0x27020+j,0x26fe8+i,0x26ff8+i]:[base+26,base+27,base+28,base+29]
    const values=offsets.map((o,k)=>add(label+' '+(tracks?['level','pan','room','echo']:['level','pan','A','B'])[k],o))
    if(drum) add(label+' alternate pair',d+8,2,'conflicting')
    else add(label+' sidechain?',tracks?0x27008+5*j:base+32,5)
    lanes.push({label,offsets,values})
  }
  add('room?',tracks?0x26ff0:167518,3)
  add('delay?',tracks?0x27000:167526,6)
  add('bypass?',tracks?0x27007:167533)
  if(tracks) for(let k=0;k<4;k++)
    add('first block '+['room','echo','level','pan'][k],1676+(8+k)*192,192,'tentative')
  return {kind:tracks?'Tracks':'Rhythm',fields,lanes}
}
// Host preview only. Never authorize a native write from a hypothesis.
function preview(bytes,name,lane,control,value) {
  const field=inspect(bytes,name).lanes?.[lane]?.offsets[control]
  if(!Number.isInteger(field)||bytes[field]>127||!Number.isInteger(value)||value<0||value>127)
    throw Error('Unsupported edit')
  const copy=new Uint8Array(bytes)
  copy[field]=value
  return {copy,offset:field,length:1,old:bytes[field],value}
}
if(typeof module!=='undefined') module.exports={inspect,preview}
