// Complete MIDI messages at the routing boundary. Circuit never owns the audio clock.
export const profiles = {
  Tracks: {input:3, knobs:[1,2,5,11,12,13,71,74], cc:[1,74,11], target:1, out:[80,81,82]},
  Rhythm: {input:1, knobs:[21,22,23,24,25,26,27,28], cc:[25,27,29], target:2, out:[25,27,29]}
};
export const names = ['drive','tone','level'];
export const dumpRequest = part => {
  if (![0,1].includes(part)) throw RangeError('synth');
  return [240,0,32,41,1,100,64,part,247];
};
export function patch(bytes) {
  if(bytes.length!==350 || bytes[349]!==247 || bytes[8]!==0 ||
     ![0,1].includes(bytes[7]) || ![240,0,32,41,1,100,0].every((x,i)=>bytes[i]===x) ||
     !Array.from(bytes.slice(1,-1)).every(data)) return null;
  return {part:bytes[7],payload:bytes.slice(9,349)};
}
function data(x){return Number.isInteger(x)&&x>=0&&x<128}
export function nrpn(ch,msb,lsb,value){
  if(!Number.isInteger(ch)||ch<1||ch>16||![msb,lsb,value].every(data))throw RangeError('NRPN');
  return [[99,msb],[98,lsb],[6,value]].map(pair=>[175+ch,...pair]);
}
export class Circuit {
  constructor(model,port,host,output=()=>{},leader='Circuit'){
    if(!Object.hasOwn(profiles,model)||!port||!['Circuit','miniMIDI'].includes(leader))throw Error('profile');
    this.model=model; this.port=port; this.host=host; this.output=output;
    this.leader=leader; this.online=true; this.route=profiles[model];
    this.ticks=0; this.running=false; this.last=0; this.select=new Map();
  }
  get step(){return Math.floor(this.ticks/6)%16+1}
  emit(bytes,time){this.output({port:this.port,bytes,time})}
  // Called only for a local origin. Compare the committed state, never the requested value.
  local(action,time){
    const before=this.host.values();
    action();
    this.host.values().forEach((value,i)=>{
      if(this.online&&value!==before[i])this.emit([175+this.route.target,this.route.out[i],value],time)
    });
  }
  release(){this.host.release();this.select.clear()}
  stop(){this.running=false;this.release()}
  disconnect(){this.stop();this.online=false}
  watchdog(time){if(this.running && time-this.last>500)this.stop()}
  system(owner,bytes,time){
    if(!this.online||owner!==this.leader)return false;
    const [s,a,b]=bytes;
    if(s===242 && bytes.length===3 && data(a)&&data(b)){
      this.release();this.ticks=(a+128*b)*6;
    }else if(bytes.length!==1)return false;
    else if(s===250){this.release();this.running=true;this.ticks=0}
    else if(s===251)this.running=true;
    else if(s===252)this.stop();
    else if(s===248){if(this.running)this.ticks++}
    else return false;
    this.last=time;
    if(owner==='miniMIDI')this.emit([...bytes],time);
    return true;
  }
  input({port,bytes,time}){
    if(!this.online||port!==this.port||!Number.isFinite(time)||!bytes)return false;
    const [s,a,b]=bytes;
    if(!Number.isInteger(s)||s<128||s>255)return false;
    if(s>=240)return this.system('Circuit',bytes,time);
    const ch=(s&15)+1,op=s>>4;
    if(!data(a))return false;
    if(op===12&&bytes.length===2){
      if(ch===16)return {project:a%64,queued:a>=64};
      if(this.model==='Tracks'&&ch<=2&&a<64)return {synth:ch,patch:a};
      return false;
    }
    if(bytes.length!==3||!data(b))return false;
    if(op===11){
      // Data Entry MSB only. RPN selection cancels a stale NRPN.
      if(a===99){this.select.set(ch,[b]);return true}
      if(a===100||a===101){this.select.delete(ch);return true}
      const pair=this.select.get(ch);
      if(a===98&&pair){pair[1]=b;return true}
      if(a===6&&pair?.length===2)return {ch,nrpn:[...pair],value:b};
    }
    if(ch!==this.route.input)return false;
    if(op===8||op===9){this.host.key(a,op===9?b:0);return true}
    if(op!==11)return false;
    if(a===120||a===123){this.release();return true}
    const i=this.route.cc.indexOf(a);
    if(i<0)return false;
    this.host.set(i,b);return true;
  }
}
// R94 delegates its third keybed to Circuit. Browser edits still use the revision gate.
export function reed(engine){
  return {
    key:(n,v)=>engine.send(2,0,v?144:128,n,v),
    set:(i,v)=>engine.send(2,2,i,v),
    values:()=>{const state=engine.state();return names.map(n=>state[n])},
    release:()=>engine.send(2,9)
  }
}
// Original synthetic external pattern. The follower has no pattern, only incoming notes.
export class Pattern {
  constructor(link){
    this.link=link;this.ticks=0;this.note=null;
    this.notes=[60,null,67,null,63,70,null,67,60,null,72,70,null,67,63,null];
  }
  send(bytes,time){return this.link.input({bytes,port:this.link.port,time})}
  play(time){this.ticks=0;this.note=null;this.send([250],time);this.hit(time)}
  hit(time){
    const pitch=this.notes[(this.ticks/6)%16];
    if(pitch!==null){this.note=pitch;this.send([143+this.link.route.input,pitch,this.velocity?.[(this.ticks/6)%16]??96],time)}
  }
  pulse(time){
    if(!this.link.running)return;
    this.send([248],time);this.ticks++;
    if(this.ticks%6===4&&this.note!==null){
      this.send([127+this.link.route.input,this.note,0],time);this.note=null;
    }
    if(this.ticks%6===0)this.hit(time);
  }
  stop(time){this.send([252],time);this.note=null}
}

// A receiving parameter bank, not a claim about on-device indicators or acknowledgements.
export function receiver(model,port){
  const route=profiles[model],values=[null,null,null];
  return {values,accept(packet){
    const [status,cc,value]=packet.bytes;
    const i=route.out.indexOf(cc);
    if(packet.port!==port||status!==175+route.target||packet.bytes.length!==3||i<0||!data(value))return false;
    values[i]=value;
    return true;
  }};
}
