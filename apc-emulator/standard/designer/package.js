import {placement} from '../native/shared.js';

// Embed one MM2 group in a stock Pico flash receiver. Preserve the SDK's RP2350
// family-specific preamble, renumber only blocks belonging to the target family.
import {ABI,previewPlacement} from '../native/group.js';
import {slotStart} from '../native/link-project.js';
import {crc32,ramp,fromHex} from '../native/protocol.js';
import {parseCommands} from '../native/test-group.js';
import {files} from '../native/projects.js';

export const targets={
 rp2040:{name:'Pico',file:'pico.uf2',family:0xe48bff56,sram:264,flash:2048},
 rp2350:{name:'Pico 2',file:'pico2.uf2',family:0xe48bff59,sram:520,flash:4096}
};
const flash=0x10000000,offset=0x10000;
const view=bytes=>new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
function require(ok,msg){if(!ok)throw Error(msg)}
export function sceneMedia(project){
 if(!project.circuit)return null;
 const hex=project.circuit.media;
 require(typeof hex==='string'&&hex.length<=16777216&&hex.length>=4160&&hex.length%2===0,'Invalid Circuit data.');
 const bin=new Uint8Array(hex.length/2);
 for(let i=0;i<hex.length;i+=65536)bin.set(fromHex(hex.slice(i,i+65536)),i/2);
 const data=view(bin);
 require(data.getUint32(24,true)===(project.circuit.compact?1:0),'Inconsistent sample encoding.');
 const frames=data.getUint32(12,true);
 require(data.getUint32(0,true)===0x3153434d&&data.getUint32(4,true)===bin.length&&frames>=1&&frames<=2880000,'Invalid Circuit media header.');
 return bin;
}
export function packBoot(project,image) {
 const destination=project.destination??image.base;
 require(project.format===image.format,'Project format changed. Rebuild first.');
 const {payload}=previewPlacement(image,destination);
 const mounts=files(project),commands=parseCommands(project.commands||'');
 const n=mounts[0]?.length||0,m=mounts[1]?.length||0;
 const media=sceneMedia(project);
 const record=new Uint8Array(32+payload.length+n+m+8*commands.length+128+(media?.length||0));
 const data=view(record);
 [media?0x3242464d:0x3142464d,ABI,payload.length,n,m,commands.length,destination].forEach((value,i)=>data.setUint32(i*4,value,true));
 record.set(payload,32);
 let pos=32+payload.length;
 for(const mount of mounts){record.set(mount,pos);pos+=mount.length}
 for(const pair of commands)for(const value of pair){data.setInt32(pos,value,true);pos+=4}
 record.set(ramp(image.format),pos);
 if(media)record.set(media,pos+128);
 data.setUint32(28,crc32(record.subarray(32),crc32(record.subarray(0,28))),true);
 return {record,payload,destination,first:(destination-slotStart)/(image.pool?.unit??2048)+1,slots:image.pool?placement(image,destination).slots:Math.ceil(payload.length/2048)};
}

export function assemble(template,target,record,offset=0x10000){
 const info=targets[target];
 require(info&&record[40+view(record).getUint32(8,true)-24]===(target==='rp2040'?1:2),'Wrong boot group for processor.');
 require(template.length>0&&template.length%512===0,'Invalid UF2 template.');
 const extra=Math.ceil(record.length/256);
 const head=target==='rp2350'?1:0;
 const count=template.length/512-head;
 require(count>0&&count*256<=offset&&offset+extra*256<=info.flash*1024,'Needs '+(offset+extra*256).toLocaleString('en-US')+' B of flash. '+info.name+' has '+info.flash+' KiB. Choose a smaller scene or a larger board.');
 const uf2=new Uint8Array(template.length+extra*512);
 uf2.set(template);
 const data=view(uf2);
 for(let i=0;i<count+extra;i++){
   const pos=(i+head)*512;
   const addr=flash+(i<count?i*256:offset+(i-count)*256);
   if(i<count){
     const read=k=>data.getUint32(pos+k,true);
     require(read(0)===0x0a324655&&read(4)===0x9e5d5157&&read(12)===addr&&read(16)===256&&
       read(20)===i&&read(24)===count&&read(28)===info.family&&read(508)===0x0ab16f30,'Wrong or damaged UF2 template.');
   }else{
     const from=(i-count)*256;
     uf2.set(template.subarray(head*512,head*512+32),pos);
     data.setUint32(pos+12,addr,true);
     data.setUint32(pos+20,i,true);
     uf2.set(record.subarray(from,from+256),pos+32);
     data.setUint32(pos+508,0x0ab16f30,true);
   }
   data.setUint32(pos+24,count+extra,true);
 }
 return {uf2,core:count*256,used:(count+extra)*256,end:offset+extra*256};
}
export async function makeFirmware(project,image,receiver){
 require(!image.pool,'Shared racks require the performance runtime.');
 const packed=packBoot(project,image);
 const response=await fetch(new URL(receiver||targets[image.target].file,import.meta.url));
 require(response.ok,'Could not load the USB receiver for this board.');
 const template=new Uint8Array(await response.arrayBuffer());
 return {...packed,...assemble(template,image.target,packed.record)};
}
