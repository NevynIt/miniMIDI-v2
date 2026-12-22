// Browser side of rack.hpp. Only a readback from Alpha advances the desk.
// Array indices and board names are A, B, C, D. All blocks are 48 frames.
export const workers = {voice:2, room:4, answer:8}
export const stereo = {straight:9, crossed:6, splitLeft:5, splitRight:10, left:1, right:8, sumLeft:3}
export const names = ['ok','waiting','ready','applied','missing','late','stale','reboot',
  'invalid','feedback','cpu','ram','lanes','busy','refused','conflict','unavailable','panic']
const properties = ['parts','lr','fxFrom','voice','send','wet','answer','room']
function check(x, max=0xffffffff) {
  if (!Number.isInteger(x) || x < 0 || x > max) throw RangeError('Field outside wire range')
  return x
}
function crc(p) {
  let v=65535
  for (let i=0;i<p.length-2;i++) {
    v ^= p[i]<<8
    for (let b=0;b<8;b++) v=((v<<1) ^ (v&32768?0x1021:0)) & 65535
  }
  return v
}
export function cue(snapshot,id,when,changes={}) {
  const p=new Uint8Array(40), v=new DataView(p.buffer)
  p.set([1,1])
  if (!id || !when || snapshot.boot.length!==4) throw RangeError('Supply request, block and boots')
  const fields=[id,snapshot.revision,when,...snapshot.boot]
  fields.forEach((value,i)=>v.setUint32(2+i*4,check(value),true))
  // Carry forward the voices that still qualify. Editing Print must never
  // bring a rebooted worker back without an explicit request for its layer.
  const plan={...snapshot.live,parts:snapshot.eligible,...changes}
  if (Object.keys(changes).some(key=>!properties.includes(key))) throw RangeError('Unknown plan field')
  properties.forEach((key,i)=>p[30+i]=check(plan[key],255))
  v.setUint16(38,crc(p),true)
  return p
}
export function state(p) {
  if (!(p instanceof Uint8Array) || p.length!==56) throw Error('Expected a 56-byte R117 state')
  const v=new DataView(p.buffer,p.byteOffset,p.byteLength)
  if (p[0]!==1 || p[1]!==3 || v.getUint16(54,true)!==crc(p) || p[51] || p[52] || p[53] ||
      !names[p[50]] || (p[18]&~14) || p[19]>15 || p[20]!==1 || p[25]>1 ||
      p.slice(21,25).some(x=>x>127) || (p[46]&~p[18]) || (p[48]&~p[47]) || (p[47]|p[49])>15)
    throw Error('Invalid R117 state')
  const word=at=>v.getUint32(at,true)
  const live=Object.fromEntries(properties.map((key,i)=>[key,p[18+i]]))
  return {boot:[2,6,10,14].map(word),live,revision:word(26),appliedAt:word(30),appliedId:word(34),
    request:word(38),target:word(42),eligible:p[46],need:p[47],got:p[48],fault:p[49],
    result:names[p[50]],pending:p[50]===1 || p[50]===2}
}
