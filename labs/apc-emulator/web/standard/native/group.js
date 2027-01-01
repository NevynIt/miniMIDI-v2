import {sharedMagic,placement,relocate} from './shared.js';
// MM2G v1. The loader can write a file straight to its destination.
// The tail describes the whole file, including an ordered table of 16-bit offsets.
import {slotStart,slotEnd,formats} from './link-project.js';
const magic=0x47324d4d, header=24;
export const ABI=0x4d4d0201;
const chips={rp2040:1,rp2350:2};
const address=n=>Number.isInteger(n)&&n>=slotStart&&n<slotEnd&&n%2048===0;

export function packGroup(image){
  const {target,format,base,entry,bin,fixups,pool,split,symbols}=image;
  if(!Object.hasOwn(chips,target)||!Object.hasOwn(formats,format)||!address(base)||
     !(bin instanceof Uint8Array)||!Number.isInteger(entry)||entry<=base||entry>=base+bin.length||
     !(entry&1)||!Array.isArray(fixups))throw Error('Missing Arm group metadata.');
  if(fixups.length>65535)throw Error('Too many relocation records.');
  const size=pool?split.state:bin.length;
  const result=new Uint8Array(pool?placement(image,base).length:size+fixups.length*2+header);
  if(!pool&&result.length>slotEnd-base)throw Error('The image fits but the group and its placement table exceed this pool.');
  result.set(bin.subarray(0,size));
  const bytes=new DataView(result.buffer);
  let next=0;
  for(const [index,at] of fixups.entries()){
    if(!Number.isInteger(at)||at<next||at%4||at+4>size)throw Error('Invalid relocation offset.');
    const pointer=bytes.getUint32(at,true);
    if(pointer<base||pointer>base+bin.length)throw Error('Address outside the group.');
    if(pool)bytes.setUint32(size+4*index,at,true);
    else bytes.setUint16(size+2*index,at,true);
    next=at+4;
  }
  const last=result.length-header;
  if(pool){
    [pool.modules,pool.unit,pool.buffers,pool.other,split.rings-size,split.end-split.rings,
     pool.panel?symbols.mm_panel-base:0,0].forEach((v,i)=>bytes.setUint32(last-32+i*4,v,true));
  }
  bytes.setUint32(last,pool?sharedMagic:magic,true);
  bytes.setUint32(last+4,ABI,true);
  bytes.setUint8(last+8,chips[target]);
  bytes.setUint8(last+9,formats[format]);
  bytes.setUint16(last+10,fixups.length,true);
  bytes.setUint32(last+12,base,true);
  bytes.setUint32(last+16,entry-base,true);
  bytes.setUint32(last+20,size,true);
  return result;
}

// Independent host check of what the receiver should have after the copy.
export function previewPlacement(image,destination){
  const payload=packGroup(image);
  if(image.pool)placement(image,destination);
  else if(!address(destination)||payload.length>slotEnd-destination)throw Error('Choose a free run of consecutive module slots.');
  const bin=image.bin.slice();
  const view=new DataView(bin.buffer,bin.byteOffset,bin.byteLength);
  const delta=destination-image.base;
  for(const at of image.fixups)view.setUint32(at,image.pool?relocate(image,destination,view.getUint32(at,true)):view.getUint32(at,true)+delta,true);
  return {payload,bin,entry:image.entry+delta};
}
