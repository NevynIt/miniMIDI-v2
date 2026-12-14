// O001/T040, offline only. Reads receipts, never opens USB.
const RELEASE="e908a0de85089ecb7feee028d49c72f205284f59568f5c9b5aecc8b9d65714b3";
const ORACLE="75910e4d4e3feb6c3a4b025b331f8309f3883800f9cc8da69c2969fd1cea6f95";
const WAIT=2000000, STOP_WAIT=250000, PACKETS=64, SIZE=96, BYTES=6144;
const COMPLETED=0, DISPOSITION={NEVER:0,PENDING:1,COMPLETED:2,CANCELLED:3,BLOCKED:4,QUIESCENT:5};
const ck=(ok,msg)=>{if(!ok)throw Error(msg);};
const eq=(a,b,at)=>ck(a===b,at+": expected "+JSON.stringify(b)+", observed "+JSON.stringify(a));
const n=(x)=>Number.isSafeInteger(x)&&x>=0;
const present=(x)=>typeof x==="string"&&x.trim().length>0;
const hex=(s)=>typeof s==="string"&&s.length%2===0&&/^[0-9a-f]*$/.test(s);
const nonhex=(s)=>hex(s)&&s.length>0;
const bhex=(n)=>n.toString(16).padStart(2,"0");
const fromHex=(s)=>{ck(hex(s),"noncanonical byte hex");return Uint8Array.from(s.match(/../g)||[],x=>parseInt(x,16));};
const asHex=(a)=>Array.from(a,bhex).join("");
const canonHex=s=>s.replace(/\s/g,"").toLowerCase();
const sameFields=(a,b,ks,at)=>ks.forEach(k=>eq(a?.[k],b?.[k],at+"."+k));
const bytesEq=(a,b,at)=>{
  ck(hex(a)&&hex(b),at+" noncanonical/missing bytes");
  if(a===b)return;
  let p=0;while(p<Math.min(a.length,b.length)&&a.slice(p,p+2)===b.slice(p,p+2))p+=2;
  const show=x=>x.length>p?"0x"+x.slice(p,p+2):"end of data";
  throw Error(at+": byte "+p/2+" expected "+show(b)+", observed "+show(a)+
    " ("+a.length/2+" observed vs "+b.length/2+" expected bytes)");
};
const empty=(a,why)=>ck(Array.isArray(a)&&a.length===0,why+": "+JSON.stringify(a));
function shaText(str) {
  const b=typeof str==="string"?[]:Array.from(str);
  for(const c of typeof str==="string"?str:""){
    const n=c.codePointAt(0);
    if(n<0x80)b.push(n);
    else if(n<0x800)b.push(0xc0|(n>>6),0x80|(n&63));
    else if(n<0x10000)b.push(0xe0|(n>>12),0x80|((n>>6)&63),0x80|(n&63));
    else b.push(0xf0|(n>>18),0x80|((n>>12)&63),0x80|((n>>6)&63),0x80|(n&63));
  }
  const bits=8*b.length; b.push(128);while(b.length%64!==56)b.push(0);
  for(let i=7;i>=0;i--)b.push(Math.floor(bits/256**i)&255);
  const K=[],H=[], primes=[];
  for(let i=2;K.length<64;i++)if(!primes.some(p=>i%p===0)){
    primes.push(i);
    const word=f=>Math.floor((f-Math.floor(f))*4294967296)|0;
    K.push(word(Math.cbrt(i)));if(H.length<8)H.push(word(Math.sqrt(i)));
  }
  const rot=(v,n)=>(v>>>n)|(v<<(32-n));
  for(let j=0;j<b.length;j+=64){
    const w=Array.from({length:16},(_,i)=>(b[j+i*4]<<24)|(b[j+i*4+1]<<16)|(b[j+i*4+2]<<8)|b[j+i*4+3]);
    for(let i=16;i<64;i++){
      const a=w[i-15],z=w[i-2];
      w[i]=(w[i-16]+(rot(a,7)^rot(a,18)^(a>>>3))+w[i-7]+(rot(z,17)^rot(z,19)^(z>>>10)))|0;
    }
    let [a,c,d,e,f,g,h,k]=H;
    for(let i=0;i<64;i++){
      const x=(k+(rot(f,6)^rot(f,11)^rot(f,25))+((f&g)^(~f&h))+K[i]+w[i])|0;
      const y=((rot(a,2)^rot(a,13)^rot(a,22))+((a&c)^(a&d)^(c&d)))|0;
      [a,c,d,e,f,g,h,k]=[(x+y)|0,a,c,d,(e+x)|0,f,g,h];
    }
    [a,c,d,e,f,g,h,k].forEach((v,i)=>H[i]=(H[i]+v)|0);
  }
  return H.map(v=>(v>>>0).toString(16).padStart(8,"0")).join("");
}

function pinned(mText,oText,sha=shaText) {
  eq(sha(mText),RELEASE,"T034 release digest");eq(sha(oText),ORACLE,"T034 oracle digest");
  const m=JSON.parse(mText),o=JSON.parse(oText);
  eq(m.release,"O001-T034-P1-v1","release ID");eq(o.version,"T034-P1-v1","oracle ID");
  eq(m.sha256["T034-pcm1.json"],ORACLE,"manifest oracle link");
  eq(o.snapLE32.length,64,"LE32 layout words");
  eq(o.snapshotBytes,256,"snapshot bytes");eq(o.packetsPerCapture,PACKETS,"packet slots");
  eq(o.framesPerPacket,48,"PCM frames per packet");eq(o.packetBytes,SIZE,"slot bytes");
  const device=canonHex(o.deviceHex), config=o.configBlocks.map(row=>canonHex(row[1])).join("");
  eq(device.length/2,18,"device descriptor size");eq(config.length/2,127,"config descriptor size");
  eq(sha(fromHex(device)),m.deviceDescriptorSHA256,"device descriptor digest");
  eq(sha(fromHex(config)),m.configDescriptorSHA256,"configuration descriptor digest");
  for(let e=1;e<=15;e++)eq(sha(fromHex(burstHex(e))),m.expected6144ByteBurstSHA256[e],"epoch "+e+" independent sample oracle");
  return {m,o,device,config};
}
function sample(e,p,i){return ((e&1)<<15)|((e>>1)<<12)|((48*p+i)&0xfff);}
function packetHex(e,p){
  ck(e>=1&&e<=15,"epoch outside sample oracle");
  return Array.from({length:48},(_,i)=>{const a=sample(e,p,i);return bhex(a&255)+bhex(a>>>8);}).join("");
}
function burstHex(e){return Array.from({length:PACKETS},(_,p)=>packetHex(e,p)).join("");}
const ID={path:"3-1",vid:"cafe",pid:"4009",bcdDevice:"0301",config:1,speed:"full",
  serial:"5044187858B16B0C",product:"MiniMIDI V2 PCM IN YD p1v1"};
const ZERO={path:"3-2",vid:"2e8a",pid:"000c",serial:"5044466888A8CC1C"};
const u64=(s,k)=>(BigInt(s[k+"Hi"])<<32n)|BigInt(s[k+"Lo"]);
const word=(n)=>bhex(n&255)+bhex((n>>>8)&255);
const GET_ALT="810a000001000100", GET_CFG="8008000000000100";
const snapSetup=j=>"c050"+word(j)+"01000001";
function decode(data,o) {
  const b=fromHex(data);eq(b.length,256,"EP0 snapshot exact length");
  const d=new DataView(b.buffer), s=Object.fromEntries(o.snapLE32.map((k,i)=>[k,d.getUint32(i*4,true)]));
  eq(s.magic4,0x31533150,"snapshot P1S1 magic");
  return s;
}
function tags(p) {
  const groups=["J0","J1","J2","J3","J4","J5","J6","blockedProbe"];
  const pool=[];
  for(const name of groups){
    const ts=p.tags?.[name];
    ck(Array.isArray(ts)&&ts.length<=(name==="J2"||name==="J3"?20:1),name+" preplanned challenge bound");
    if(["J0","J1"].includes(name))eq(ts.length,1,name+" challenge required");
    for(const t of ts){
      ck(typeof t==="string"&&/^[0-9A-F]{4}$/.test(t)&&t!=="0000",name+" noncanonical/zero challenge");
      ck(!pool.includes(t),name+" reused challenge "+t);pool.push(t);
    }
  }
}
function checkBindings(p,r,f){
  ck(n(p.us)&&p.us<r.us,"precommitted monotonic plan timestamp missing");
  const h=r.binding;
  ck(p.candidate&&present(p.candidate.build)&&/^[0-9a-f]{64}$/.test(p.candidate.uf2Sha256??""),"unknown candidate");
  sameFields(p.profile,ID,Object.keys(ID),"independent candidate profile");
  tags(p);ck(typeof p.restartPlanned==="boolean","missing precommitted restart intent");
  ck(h&&present(h.handle)&&present(h.instance)&&n(h.openUs)&&n(h.closeUs)&&p.us<=h.openUs&&h.openUs<h.closeUs&&h.closeUs<=r.us,"bound parent/handle lifetime");
  eq(h.exclusive,true,"exclusive USB handle");eq(h.acInterface,0,"control interface");eq(h.asInterface,1,"streaming interface");
  eq(h.concurrentAlsa,false,"no ALSA client");ck(present(h.ownershipRef),"missing claim/driver receipt");
  ck(Array.isArray(h.driverActions),"missing preprobe/driver action record");
  const a=h.before,z=h.after;
  for(const s of [a,z]){
    sameFields(s,p.profile,Object.keys(ID),"observed parent");
    sameFields(s,a,["bus","address","instance"],"same open candidate");
    eq(s.instance,h.instance,"bound instance");
    ck(n(s.bus)&&s.bus>0&&n(s.address)&&s.address>0&&s.address<=127,"USB bus/address");
    bytesEq(s.deviceHex,f.device,"live binary device descriptor");
    bytesEq(s.configHex,f.config,"live binary configuration");
    // T034 strings are raw UTF-16LE USB descriptor values, lang ID 0409.
    for(const [i,v] of Object.entries(f.o.strings)){
      const body=i==="0"?"0904":Array.from(v,c=>word(c.charCodeAt(0))).join("");
      bytesEq(s.stringHex?.[i],bhex(2+body.length/2)+"03"+body,"live USB string descriptor "+i);
    }
    sameFields(s.probe,ZERO,Object.keys(ZERO),"unchanged Zero identity");sameFields(s.probe,a.probe,["bus","address"],"unchanged Zero address");
  }
  return h;
}
function checkProvenance(p,r,f) {
  const b=r.build, l=r.load;
  ck(b&&l,"missing separately reviewed build/load evidence");
  sameFields(b.candidate,p.candidate,["build","uf2Sha256"],"linked artifact");
  sameFields(l.candidate,p.candidate,["build","uf2Sha256"],"guarded load");
  eq(b.releaseSHA256,RELEASE,"linked P1 release");sameFields(b,f.m,["tinyusb","sdk","deviceDescriptorSHA256","configDescriptorSHA256"],"compiled pins");
  for(const [k,v] of Object.entries({isolatedNativeOverlay:true,installedSdkUnchanged:true,linkedEarlyGuard:true,linkedTaggedDcdQueueConsume:true,
    actualArmAndBank0:true,noFake:true,stockCancel:false,oneProducer:true,flowControl:false}))eq(b[k],v,"build "+k);
  eq(l.verified,true,"verified exact artifact");eq(l.separateBoot,true,"separate boot");
  eq(l.bootInstance,r.binding.instance,"chosen configured boot");
  for(const [x,ks] of [[b,["build","branch","object","elfUf2","descriptors"]],[l,["verifyLoad","boot"]]])for(const k of ks)ck(present(x.refs?.[k]),"missing source receipt "+k);
}
function reader(p,r,f,h){
  const pos={i:0,last:h.openUs,base:null,lastSnap:null,tagIndex:{}};
  function next(name,kind){
    const x=r.ops?.[pos.i];
    ck(x,"not observed: "+name);
    eq(x.name,name,"operation "+pos.i);eq(x.kind,kind,name+" kind");eq(x.handle,h.handle,name+" actual handle");
    ck(n(x.startUs)&&n(x.endUs)&&x.startUs>=pos.last&&x.startUs<=x.endUs&&x.endUs<=h.closeUs,name+" host timing/ownership");
    ck(x.endUs-x.startUs<=WAIT,name+" host deadline");
    pos.i++;pos.last=x.endUs;return x;
  }
  function get(name,setup,data){
    const x=next(name,"control");
    bytesEq(x.setupHex,setup,name+" raw setup");eq(x.rc,data===undefined?256:data.length/2,name+" actual libusb control return");
    if(data!==undefined)bytesEq(x.dataHex,data,name+" raw reply");
    else eq(x.dataHex?.length,512,name+" retained snapshot bytes");
    return x;
  }
  function set(name,alt,want=0){
    const x=next(name,"set-alt");
    eq(x.call,"libusb_set_interface_alt_setting",name+" host API");eq(x.interface,1,name+" AS interface");
    eq(x.alt,alt,name+" requested alt");eq(x.rc,want,name+" actual libusb rc");
    if(x.setupHex!==undefined)bytesEq(x.setupHex,"010b"+word(alt)+"01000000",name+" captured SET_INTERFACE setup");
    return x;
  }
  function snap(name,{clean=true}={}){
    const k=pos.tagIndex[name]??0, tag=p.tags[name]?.[k];
    ck(tag,"unplanned/excess read "+name);pos.tagIndex[name]=k+1;
    const j=parseInt(tag,16), x=get(name,snapSetup(j)), s=decode(x.dataHex,f.o);
    eq(s.challenge16,j,name+" distinct request/reply tag");
    if(pos.base)sameFields(s,pos.base,["busResetSeq","mountSeq","effectiveConfig"],name+" same device boot/config observation");
    else {eq(s.effectiveConfig,1,"snapshot configuration");pos.base=s;}
    ck(u64(s,"uptimeUs")>0n&&(!pos.lastSnap||u64(s,"uptimeUs")>u64(pos.lastSnap,"uptimeUs")),name+" uptime did not advance");
    if(pos.lastSnap){
      ck(s.eventOrdinal>=pos.lastSnap.eventOrdinal,name+" event order regressed");
      ck((s.faultBits&pos.lastSnap.faultBits)===pos.lastSnap.faultBits&&s.nAmbiguous>=pos.lastSnap.nAmbiguous&&
        s.lateOldEvents>=pos.lastSnap.lateOldEvents,name+" sticky fault/ambiguity cleared");
    }
    for(const key of ["stopEntryOrd","fenceOrd","activeStartOrd","firstArmOrd","firstIrqOrd","firstConsumedOrd"])
      ck(s[key]<=s.eventOrdinal,name+" "+key+" exceeds sampled ordinal");
    eq(s.reserved0,0,name+" reserved0");eq(s.reserved1,0,name+" reserved1");
    if(clean){eq(s.faultBits,0,name+" sticky fault");eq(s.nAmbiguous,0,name+" ambiguous ownership");eq(s.lateOldEvents,0,name+" late old events");}
    pos.lastSnap=s;
    return {s,x};
  }
  function burst(name,e){
    const x=next(name,"iso");
    eq(x.endpoint,0x81,name+" actual ISO endpoint");eq(x.overallStatus,COMPLETED,name+" ISO transfer status");
    eq(x.terminalCallbacks,1,name+" terminal callback count");eq(x.outstandingBefore,0,name+" previous URBs still outstanding");
    eq(x.outstandingAfter,0,name+" terminal/reaped proof");
    ck(present(x.urb)&&n(x.submittedUs)&&n(x.completedUs)&&n(x.reapedUs)&&
      x.startUs<=x.submittedUs&&x.submittedUs<=x.completedUs&&x.completedUs<=x.reapedUs&&x.reapedUs===x.endUs,name+" submit/completion/reap timestamps");
    eq(x.cancelled,false,name+" host cancellation");
    ck(Array.isArray(x.packets),name+" missing raw packet descriptors");eq(x.packets.length,PACKETS,name+" raw descriptor count");
    ck(hex(x.bufferHex),name+" missing raw ISO buffer bytes");eq(x.bufferHex.length/2,BYTES,name+" raw buffer length");
    for(const [i,z] of x.packets.entries()){
      const at=name+" packet "+i;
      eq(z.slot,i,at+" slot");eq(z.offset,i*SIZE,at+" buffer offset");
      eq(z.status,COMPLETED,at+" descriptor status");eq(z.requestedLength,SIZE,at+" descriptor budget");
      eq(z.actualLength,SIZE,at+" actual length");
      bytesEq(x.bufferHex.slice(z.offset*2,(z.offset+z.actualLength)*2),packetHex(e,i),at+" epoch "+e);
    }
    return x;
  }
  return {pos,next,get,set,snap,burst,peek:()=>r.ops?.[pos.i]};
}
const liveKeys=["ticket","epoch","p","bank","len","bankCtrl16","epFlags","bufStatus"];
const showBank=(s,suffix)=>Object.fromEntries(liveKeys.map(k=>[k,s[suffix+"."+k]]));
const zeroBank=(s,k,at)=>liveKeys.forEach(x=>eq(s[k+"."+x],0,at+" "+x));
function bank64(b,e,at){
  ck(b.ticket>0,at+" no real p64 ticket");eq(b.epoch,e,at+" epoch");eq(b.p,64,at+" index");
  eq(b.bank,0,at+" hardware bank");eq(b.len,SIZE,at+" published length");
  eq(b.epFlags,1,at+" enabled single-bank native endpoint");eq(b.bufStatus,0,at+" pending BUFF_STATUS");
  ck(b.bankCtrl16<=65535,at+" bank control exceeds 16 bits");
  eq(b.bankCtrl16&0x8400,0x8400,at+" real AVAIL|FULL");
  eq(b.bankCtrl16&0x3ff,SIZE,at+" bank control length");
}
function firstArm(s,e,at,terminal){
  ck(s.activeStartOrd>0&&s.firstArmOrd>s.activeStartOrd,at+" start/arm order");
  ck(s.firstTicket>0,at+" no first DCD ticket");
  eq(s.firstEpoch,e,at+" first arm epoch");eq(s.firstP,0,at+" first arm p0");
  eq(s.firstLen,SIZE,at+" first arm length");eq(s.firstSampleBits,sample(e,0,0),at+" sample published to DPRAM");
  if(terminal){
    ck(s.firstArmOrd<s.firstIrqOrd&&s.firstIrqOrd<s.firstConsumedOrd,at+" arm→IRQ→consume order");
    eq(s.firstIrqTicket,s.firstTicket,at+" first IRQ ticket");
    eq(s.firstConsumedTicket,s.firstTicket,at+" first foreground consumed ticket");
  }else{
    for(const k of ["firstIrqOrd","firstConsumedOrd","firstIrqTicket","firstConsumedTicket"])eq(s[k],0,at+" first prematurely completed "+k);
  }
}
const firstIdentity=["activeStartOrd","firstArmOrd","firstTicket","firstEpoch","firstP","firstLen","firstSampleBits"];
const firstComplete=[...firstIdentity,"firstIrqTicket","firstIrqOrd","firstConsumedTicket","firstConsumedOrd"];
const stopPreserved=[...liveKeys.map(k=>"stopEntry."+k),"lastStopDisposition","lastStopEpoch","stopEntryOrd","fenceOrd",
  "fenceOwnedMask","fenceBufStatus","fenceOldRefs","terminalTicket","terminalIrqTicket","terminalConsumedTicket",
  "cancelAckTicket","stopHwOwnedMask","stopRefsAtEntry"];
function quiescent(s,at){
  zeroBank(s,"live",at+" live");eq(s.nQueuedRefs,0,at+" queued references");
  for(const k of ["fenceOwnedMask","fenceBufStatus","fenceOldRefs"])eq(s[k],0,at+" "+k);
}
function armedCounts(s,completed,at){
  for(const [k,v] of Object.entries({nArm:65,preloadCount:65,nHwComplete:completed,nSwConsumed:completed,nProvenCancel:0,nQueuedRefs:0}))
    eq(s[k],v,at+" "+k);
}
function verdict(p,r,f) {
  const out={origin:p?.origin??"unclassified"};
  const layer=(key,fn)=>{
    try{const x=fn();out[key]={status:"MATCH",...(x?.summary?{observed:x.summary}:{})};return x;}
    catch(e){out[key]={status:"NOT PROVEN",reason:e.message};}
  };
  const omit=(key,why)=>out[key]={status:"NOT PROVEN",reason:why};
  layer("provenance",()=>checkProvenance(p,r,f));
  const h=layer("binding",()=>checkBindings(p,r,f));
  if(!h){
    for(const k of ["P","A","R","B","S","finish","guard"])omit(k,"exact same-parent host ownership unavailable");
    return out;
  }
  const v=reader(p,r,f,h);
  const P=layer("P",()=>{
    v.get("config",GET_CFG,"01");
    for(const [key,setup,data] of f.o.clockControls)v.get(key,canonHex(setup),canonHex(data));
    v.get("alt0.before",GET_ALT,"00");
    const j0=v.snap("J0").s;
    eq(j0.asAlt,0,"J0 actual alt0");ck(j0.lastEpoch<=14,"no unused band for initial capture");
    quiescent(j0,"J0 prior state");
    if(j0.lastEpoch===0)eq(j0.lastStopDisposition,DISPOSITION.NEVER,"pristine initial stop state");
    else ck([DISPOSITION.COMPLETED,DISPOSITION.QUIESCENT].includes(j0.lastStopDisposition),"preprobe unsafe prior stop");
    v.set("set1.initial",1);v.get("alt1.initial",GET_ALT,"01");
    const j1=v.snap("J1").s, e=j0.lastEpoch+1;
    eq(j1.asAlt,1,"J1 open alt");eq(j1.lastEpoch,e,"J1 new epoch");
    const iso=v.burst("burst.initial",e);
    return {e,j1,iso,summary:{epoch:e,packets:64,bytes:6144}};
  });
  const A=P?layer("A",()=>{
    const firstPoll=v.peek()?.startUs;
    const pollLate=(start,end,where)=>ck(n(start)&&end>=start&&end-start<=STOP_WAIT,where+" outside 250 ms budget");
    let j2;
    while(v.peek()?.name==="J2"){
      const a=v.snap("J2");pollLate(firstPoll,a.x.endUs,"J2 reads");
      eq(a.s.asAlt,1,"J2 actual old alt");eq(a.s.lastEpoch,P.e,"J2 old epoch");
      j2=a.s;
    }
    ck(j2,"no J2 live-bank witness");
    bank64(showBank(j2,"live"),P.e,"J2 armed p64");armedCounts(j2,64,"J2");
    firstArm(j2,P.e,"J2 first",true);
    ck(j2.firstTicket<j2.lastIrqTicket&&j2.lastIrqTicket===j2.lastConsumedTicket&&
      j2.lastConsumedTicket<j2["live.ticket"],"J2 completed prefix/ticket ordering");
    ck(firstPoll>=P.iso.reapedUs,"host ISO transfer not reaped before armed observation");
    const stop=v.set("set0.stop",0);v.get("alt0.stopped",GET_ALT,"00");
    let j3;
    while(v.peek()?.name==="J3"){
      const a=v.snap("J3",{clean:false});pollLate(stop.startUs,a.x.endUs,"J3 stop decision");
      eq(a.s.asAlt,0,"J3 actual stopped alt");
      if(j3)eq(j3.lastStopDisposition,DISPOSITION.PENDING,"J3 read after terminal stop");
      j3=a.s;
    }
    ck(j3,"no actual alt0 entry snapshot");
    eq(j3.lastEpoch,P.e,"J3 unchanged epoch");eq(j3.lastStopEpoch,P.e,"J3 stop entry epoch");
    const entry=showBank(j3,"stopEntry"), live=showBank(j2,"live");
    bank64(entry,P.e,"J3 actual armed stop entry");
    sameFields(entry,live,["ticket","epoch","p","bank","len"],"J2→stop actual same owner");
    eq(j3.stopHwOwnedMask,1,"entry exact bank0-only ownership");eq(j3.stopRefsAtEntry,0,"entry has no queued earlier completion");
    ck(j2.eventOrdinal<j3.stopEntryOrd,"stop entry ordinal not after pre-stop observation");
    sameFields(j3,j2,firstComplete,"retained first packet evidence");
    return {j2,j3,entry,summary:{epoch:P.e,ticket:entry.ticket,bank:entry.bank,p:64}};
  }):null;
  if(!P)omit("A","initial capture stage unavailable");
  const safeStop=(s,at)=>{
    eq(s.faultBits,0,at+" faults");eq(s.nAmbiguous,0,at+" ambiguous ownership");
    eq(s.lateOldEvents,0,at+" late old completion");eq(s.cancelAckTicket,0,at+" no stock cancellation");
    ck(s.stopEntryOrd>0&&s.stopEntryOrd<s.fenceOrd,at+" stop/fence order");
  };
  const R=A?layer("R",()=>{
    const s=A.j3,k=A.entry.ticket;
    eq(s.lastStopDisposition,DISPOSITION.COMPLETED,"R requires actual COMPLETED disposition");
    safeStop(s,"R");quiescent(s,"R");
    armedCounts(s,65,"R");
    for(const f of ["terminalTicket","terminalIrqTicket","terminalConsumedTicket","lastIrqTicket","lastConsumedTicket"])eq(s[f],k,"R old "+f);
    return {summary:{epoch:s.lastEpoch,terminalTicket:k}};
  }):null;
  if(!A)omit("R","actual armed entry unavailable");
  const B=A?layer("B",()=>{
    const s=A.j3;
    eq(s.lastStopDisposition,DISPOSITION.BLOCKED,"B requires explicit RETIRE_BLOCKED");
    safeStop(s,"B");eq(s.nArm,65,"no new arm after blocked stop");eq(s.preloadCount,65,"no new preload after blocked stop");
    eq(s.nProvenCancel,0,"B not a proven cancellation");
    ck(s.nHwComplete>=64&&s.nHwComplete<=65&&s.nSwConsumed>=64&&s.nSwConsumed<=s.nHwComplete,"B transfer accounting");
    ck(s.nQueuedRefs<=4&&s.fenceOldRefs<=4&&s.fenceOwnedMask<=1&&s.fenceBufStatus<=1&&
      (s.fenceOwnedMask|s.fenceBufStatus|s.fenceOldRefs)!==0,"B lacks measured unresolved old bank/ref");
    for(const k of ["terminalTicket","terminalIrqTicket","terminalConsumedTicket"])eq(s[k],0,"B must not claim "+k);
    const l=showBank(s,"live");
    if(l.ticket===0)zeroBank(s,"live","B no live owner");
    else sameFields(l,A.entry,["ticket","epoch","p","bank","len"],"B still old owner only");
    if(v.peek()?.name==="blocked.set1"){
      ck(p.origin==="synthetic"||present(p.unsafeOpenProbeAuthorization),"do not try unsafe restart in baseline");
      v.set("blocked.set1",1,-9);v.get("blocked.alt0",GET_ALT,"00");
      const b=v.snap("blockedProbe").s;
      sameFields(b,s,["asAlt","lastEpoch","nArm","preloadCount",...firstComplete,...stopPreserved],"blocked SET1 must preserve alt0 and no arm");
      ck(b.refusedOpenCount>=s.refusedOpenCount,"blocked-refusal count regressed");
    }
    ck(!v.peek(),"unexpected operation after blocked stop; no new arm/open permitted");
    return {summary:{epoch:s.lastEpoch,oldTicket:A.entry.ticket,fenceOwnedMask:s.fenceOwnedMask,fenceOldRefs:s.fenceOldRefs}};
  }):null;
  if(!A)omit("B","actual armed entry unavailable");
  const S=R&&p.restartPlanned?layer("S",()=>{
    const e=P.e+1;
    ck(e<=15,"no next unused epoch band");
    v.set("set1.restart",1);v.get("alt1.restart",GET_ALT,"01");
    const s=v.snap("J4").s;
    eq(s.asAlt,1,"J4 fresh alt");eq(s.lastEpoch,e,"J4 exact fresh epoch");
    sameFields(s,A.j3,stopPreserved,"J4 old stop evidence persisted");
    firstArm(s,e,"J4 new DCD first-arm",false);
    ck(s.fenceOrd<s.activeStartOrd&&s.firstTicket>A.entry.ticket,"J4 activation/ticket not after old fence");
    eq(s.nArm,1,"J4 exactly one distinct arm before any host burst");
    eq(s.preloadCount,1,"J4 first preload");eq(s.nHwComplete,0,"J4 no host completion before burst");eq(s.nSwConsumed,0,"J4 no bogus foreground completion");
    eq(s.nQueuedRefs,0,"J4 no pending refs");eq(s.nProvenCancel,0,"J4 no cancelled generation");
    const first=showBank(s,"live");
    sameFields(first,{ticket:s.firstTicket,epoch:e,p:0,bank:0,len:SIZE,epFlags:1,bufStatus:0},
      ["ticket","epoch","p","bank","len","epFlags","bufStatus"],"J4 real new bank");
    ck(first.bankCtrl16<=65535,"J4 bank control exceeds 16 bits");
    eq(first.bankCtrl16&0x87ff,0x8460,"J4 p0 AVAIL|FULL/length");
    const burst=v.burst("burst.fresh",e);
    ck(burst.urb!==P.iso.urb,"ISO submission identity reused");
    const last=v.snap("J5").s;
    eq(last.asAlt,1,"J5 actual alt1");eq(last.lastEpoch,e,"J5 same new epoch");
    sameFields(last,s,firstIdentity,"J5 retained new start/arm evidence");
    sameFields(last,A.j3,stopPreserved,"J5 old stop still retained");
    firstArm(last,e,"J5 new p0 completion attribution",true);
    ck(last.nArm>=64&&last.nArm<=65&&last.preloadCount===last.nArm&&last.nHwComplete<=last.nArm&&
      last.nSwConsumed<=last.nHwComplete&&last.nSwConsumed>=1&&last.nQueuedRefs<=4,"J5 real counters inconsistent");
    eq(last.nProvenCancel,0,"J5 no fake cancellation");
    return {e,last,summary:{epoch:e,packets:64,bytes:6144,firstTicket:last.firstTicket}};
  }):null;
  if(!R)omit("S","requires proven old terminal retirement (R); B never authorizes fresh capture");
  else if(!p.restartPlanned)omit("S","second capture not planned");
  if(S)layer("finish",()=>{
    v.set("set0.final",0);v.get("alt0.final",GET_ALT,"00");
    const s=v.snap("J6",{clean:false}).s;
    eq(s.asAlt,0,"J6 final stopped alt");eq(s.lastEpoch,S.e,"J6 last actual epoch");eq(s.lastStopEpoch,S.e,"J6 actual second stop epoch");
    ck([DISPOSITION.COMPLETED,DISPOSITION.QUIESCENT,DISPOSITION.BLOCKED].includes(s.lastStopDisposition),"J6 final stop unresolved");
    eq(s.faultBits,0,"J6 final sticky fault (S is scored at J5)");
    return {summary:{lastStopDisposition:s.lastStopDisposition,fenceOwnedMask:s.fenceOwnedMask,fenceOldRefs:s.fenceOldRefs}};
  });
  else if(B||(R&&!p.restartPlanned))out.finish={status:"MATCH",observed:{stoppedAtAlt0:true,blocked:!!B}};
  else omit("finish","no complete stopped path proven");
  layer("guard",()=>{
    empty(r.errors,"raw acquisition errors");
    empty(r.residual,"unexpected transfer/data records");
    ck(P,"initial acquisition not complete");
    ck(R||B,"old stop outcome not safe/proven");
    ck(B||S||(R&&!p.restartPlanned),"safe second start not demonstrated in this plan");
    ck(!v.peek(),"unexpected leftover operation or unsafe extra attempt: "+v.peek()?.name);
    if(S)ck(out.finish.status==="MATCH","final stop witness missing");
    return {};
  });
  out.summary="Recorded predicates only; no automatic native PASS. P is separate from retirement, B is never R or S.";
  return out;
}

function example(f,mode="blocked"){
  // A positive here is synthetic evidence shape, never a silicon claim.
  const profile={...ID}, origin="synthetic", second=mode==="restart";
  const candidate={build:"SYNTHETIC-PCM1",uf2Sha256:"ab".repeat(32)};
  const tags={J0:["A0B1"],J1:["A0C2"],J2:["A0D3","A0D4"],J3:["A0E5"],J4:["A0F6"],J5:["A107"],
    J6:["A118"],blockedProbe:["A129"]};
  const p={us:50000,origin,candidate,profile,tags,restartPlanned:true};
  const stringHex=Object.fromEntries(Object.entries(f.o.strings).map(([i,v])=>{
    const b=i==="0"?"0904":Array.from(v,x=>word(x.charCodeAt(0))).join("");
    return [i,bhex(2+b.length/2)+"03"+b];
  }));
  const before={...profile,instance:"SYNTHETIC-INCARNATION",bus:3,address:57,
    deviceHex:f.device,configHex:f.config,stringHex,probe:{...ZERO,bus:3,address:42}};
  const handle="synthetic one exclusive libusb open";
  const r={us:200000,ops:[],errors:[],residual:[],
    binding:{handle,instance:before.instance,openUs:51000,closeUs:199000,exclusive:true,
      concurrentAlsa:false,acInterface:0,asInterface:1,driverActions:[],ownershipRef:"synthetic claim",before,after:{...before}},
    build:{candidate,releaseSHA256:RELEASE,deviceDescriptorSHA256:f.m.deviceDescriptorSHA256,
      configDescriptorSHA256:f.m.configDescriptorSHA256,tinyusb:f.m.tinyusb,sdk:f.m.sdk,
      isolatedNativeOverlay:true,installedSdkUnchanged:true,linkedEarlyGuard:true,linkedTaggedDcdQueueConsume:true,
      actualArmAndBank0:true,noFake:true,stockCancel:false,oneProducer:true,flowControl:false,
      refs:{build:"synthetic-build",branch:"synthetic-branch",object:"synthetic-object",elfUf2:"synthetic-image",descriptors:"synthetic-descriptors"}},
    load:{candidate,verified:true,separateBoot:true,bootInstance:before.instance,refs:{verifyLoad:"synthetic-load",boot:"synthetic-boot"}}};
  let us=52000, uptime=9000000, armTicket=10;
  const add=(name,kind,x)=>{
    const startUs=us,endUs=us+(kind==="iso"?2000:100);
    us=endUs+300;
    const op={name,kind,handle,startUs,endUs,...x};
    if(kind==="iso")Object.assign(op,{submittedUs:startUs+10,completedUs:endUs-10,reapedUs:endUs});
    r.ops.push(op);
  };
  const get=(name,setupHex,dataHex)=>add(name,"control",{setupHex,dataHex,rc:dataHex.length/2});
  const set=(name,alt,rc=0)=>add(name,"set-alt",{call:"libusb_set_interface_alt_setting",interface:1,alt,rc});
  const bank=(group,ticket,epoch,p)=>Object.fromEntries(liveKeys.map((x,i)=>[group+"."+x,[ticket,epoch,p,0,SIZE,0x8460,1,0][i]]));
  const arm=(e,base,firstTicket,done)=>({
    activeStartOrd:base,firstArmOrd:base+1,firstTicket,firstEpoch:e,firstP:0,firstLen:SIZE,
    firstSampleBits:sample(e,0,0),
    ...(done?{firstIrqTicket:firstTicket,firstConsumedTicket:firstTicket,firstIrqOrd:base+2,firstConsumedOrd:base+3}:{})
  });
  const rawSnap=(tag,s)=>{
    const a=new Uint8Array(256), v=new DataView(a.buffer);
    const fields={magic4:0x31533150,challenge16:parseInt(tag,16),busResetSeq:2,mountSeq:1,effectiveConfig:1,
      uptimeUsHi:1,uptimeUsLo:uptime,...s};
    uptime+=10000;
    f.o.snapLE32.forEach((k,i)=>v.setUint32(i*4,fields[k]??0,true));
    return asHex(a);
  };
  const j=(name,s,k=0)=>get(name,snapSetup(parseInt(tags[name][k],16)),rawSnap(tags[name][k],s));
  const iso=(name,e)=>add(name,"iso",{urb:"synthetic-"+e,endpoint:0x81,overallStatus:0,terminalCallbacks:1,outstandingBefore:0,
    outstandingAfter:0,cancelled:false,bufferHex:burstHex(e),packets:Array.from({length:64},(_,i)=>
      ({slot:i,offset:i*96,status:0,requestedLength:96,actualLength:96}))});
  get("config",GET_CFG,"01");
  for(const [k,s,b] of f.o.clockControls)get(k,canonHex(s),canonHex(b));
  get("alt0.before",GET_ALT,"00");j("J0",{eventOrdinal:2});
  set("set1.initial",1);get("alt1.initial",GET_ALT,"01");
  j("J1",{eventOrdinal:6,lastEpoch:1,asAlt:1,nArm:1,preloadCount:1,
    ...arm(1,5,armTicket,false),...bank("live",armTicket,1,0)});
  iso("burst.initial",1);
  const a=arm(1,5,armTicket,true), old=74;
  // First admissible stop poll need not already show p64.
  j("J2",{eventOrdinal:198,lastEpoch:1,asAlt:1,nArm:64,preloadCount:64,nHwComplete:64,
    nSwConsumed:64,lastIrqTicket:73,lastConsumedTicket:73,...a},0);
  j("J2",{eventOrdinal:200,lastEpoch:1,asAlt:1,nArm:65,preloadCount:65,nHwComplete:64,
    nSwConsumed:64,lastIrqTicket:73,lastConsumedTicket:73,...a,...bank("live",old,1,64)},1);
  set("set0.stop",0);get("alt0.stopped",GET_ALT,"00");
  const stop={lastStopEpoch:1,lastStopDisposition:second?2:4,...bank("stopEntry",old,1,64),stopEntryOrd:201,
    fenceOrd:205,stopHwOwnedMask:1,
    ...(second?{terminalTicket:old,terminalIrqTicket:old,terminalConsumedTicket:old}:{fenceOwnedMask:1})};
  const j3={eventOrdinal:205,asAlt:0,lastEpoch:1,nArm:65,preloadCount:65,nHwComplete:second?65:64,nSwConsumed:second?65:64,
    lastIrqTicket:second?74:73,lastConsumedTicket:second?74:73,...a,...stop,...(second?{}:bank("live",old,1,64))};
  j("J3",j3);
  if(second){
    set("set1.restart",1);get("alt1.restart",GET_ALT,"01");
    j("J4",{eventOrdinal:211,lastEpoch:2,asAlt:1,nArm:1,preloadCount:1,...stop,...arm(2,210,75,false),...bank("live",75,2,0)});
    iso("burst.fresh",2);
    j("J5",{eventOrdinal:400,lastEpoch:2,asAlt:1,nArm:65,preloadCount:65,nHwComplete:64,nSwConsumed:64,
      ...stop,...arm(2,210,75,true),...bank("live",139,2,64),lastIrqTicket:138,lastConsumedTicket:138});
    set("set0.final",0);get("alt0.final",GET_ALT,"00");
    j("J6",{eventOrdinal:410,lastEpoch:2,asAlt:0,nArm:65,preloadCount:65,nHwComplete:64,nSwConsumed:64,
      lastStopEpoch:2,lastStopDisposition:4,stopEntryOrd:402,fenceOrd:410,fenceOwnedMask:1,stopHwOwnedMask:1,
      ...bank("stopEntry",139,2,64),...bank("live",139,2,64),...arm(2,210,75,true),lastIrqTicket:138,lastConsumedTicket:138});
  }else if(mode==="blocked-probe"){
    set("blocked.set1",1,-9);
    get("blocked.alt0",GET_ALT,"00");
    j("blockedProbe",{...j3,refusedOpenCount:1});
  }
  return {plan:p,receipt:r};
}
function selftest(f,out) {
  eq(shaText("abc"),"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","SHA-256 reference");
  const a=example(f), b=example(f,"restart"), c=example(f,"blocked-probe");
  const clone=x=>JSON.parse(JSON.stringify(x));
  const isMatch=(r,k)=>r[k]?.status==="MATCH";
  let total=0;
  const run=(label,base,good,bad,reason)=>{
    const x=verdict(base.plan,base.receipt,f);
    for(const k of good)ck(isMatch(x,k),label+" expected "+k+" match; "+x[k]?.reason);
    for(const k of bad)ck(!isMatch(x,k),label+" unexpectedly matched "+k);
    if(reason)ck(bad.some(k=>x[k]?.reason?.includes(reason)),label+" failed for wrong reason "+JSON.stringify(x));
    out((reason?"REJECT ":"MATCH ")+label+" — "+(reason?bad.map(k=>k+": "+x[k].reason).join("; "):good.join(",")));
  };
  run("synthetic blocked endpoint, no restart",a,["provenance","binding","P","A","B","finish","guard"],["R","S"]);
  run("synthetic exact terminal and fresh ISO capture (final stop can block)",b,["P","A","R","S","finish","guard"],["B"]);
  run("synthetic denied SET1 actually stalls and preserves alt0",c,["P","A","B","guard"],["R","S"]);
  const op=(x,n,at=0)=>x.receipt.ops.filter(o=>o.name===n)[at];
  const edit=(x,name,field,value,at=0)=>{
    const k=f.o.snapLE32.indexOf(field);ck(k>=0,"test unknown field "+field);
    const y=op(x,name,at),a=fromHex(y.dataHex);new DataView(a.buffer).setUint32(k*4,value,true);y.dataHex=asHex(a);
  };
  const bad=(label,base,good,bad,mutate,reason)=>{const d=clone(base);mutate(d);run(label,d,good,bad,reason);total++;};
  bad("SET1 API rc0, actual GET_INTERFACE stayed alt0",a,["binding"],["P"],x=>{op(x,"alt1.initial").dataHex="00";},"raw reply");
  bad("false clock success with short read",a,["binding"],["P"],x=>{op(x,"CUR frequency").rc=3;},"actual libusb control return");
  bad("wrong RANGE frequency bytes",a,["binding"],["P"],x=>{op(x,"RANGE frequency").dataHex="010080bb000080bc000000000000";},"raw reply");
  bad("clock request addressed entity 0x0010 not 0x1000",a,["binding"],["P"],x=>{op(x,"CUR frequency").setupHex="a101000110000400";},"raw setup");
  bad("bad implicit prior ownership after Linux preprobe",a,["binding"],["P"],x=>edit(x,"J0","nQueuedRefs",1),"queued references");
  bad("challenge echoes a stale tag",a,["binding"],["P"],x=>edit(x,"J1","challenge16",0xa0b1),"distinct request/reply");
  bad("actual snapshot return shorter than retained buffer",a,["binding"],["P"],x=>{op(x,"J1").rc=128;},"actual libusb control return");
  bad("wrong live parent despite correct packet bytes",a,["provenance"],["binding","P"],x=>{x.receipt.binding.after.path="3-2";},"observed parent.path");
  bad("correct raw buffer but ISO callback has cancelled status",a,["binding"],["P"],x=>{op(x,"burst.initial").overallStatus=3;},"ISO transfer status");
  bad("one packet error under successful overall callback",a,["binding"],["P"],x=>{op(x,"burst.initial").packets[13].status=1;},"packet 13 descriptor status");
  bad("short packet padded to a full file",a,["binding"],["P"],x=>{op(x,"burst.initial").packets[2].actualLength=94;},"actual length");
  bad("wrong slot offset/packet order",a,["binding"],["P"],x=>{op(x,"burst.initial").packets[2].offset=0;},"buffer offset");
  bad("missing one ISO descriptor",a,["binding"],["P"],x=>{op(x,"burst.initial").packets.pop();},"descriptor count");
  bad("old prefix and shifted sample index",a,["binding"],["P"],x=>{
    op(x,"burst.initial").bufferHex=packetHex(1,1)+op(x,"burst.initial").bufferHex.slice(192);
  },"packet 0 epoch");
  bad("unreaped host request cannot make armed stimulus",a,["binding"],["P","A"],x=>{op(x,"burst.initial").outstandingAfter=1;},"reaped proof");
  bad("AVAIL not proven at actual stop entry",a,["P"],["A","B"],x=>edit(x,"J3","stopEntry.bankCtrl16",0x8060),"real AVAIL|FULL");
  bad("different p64 ticket at actual SET0 entry",a,["P"],["A","B"],x=>edit(x,"J3","stopEntry.ticket",75),"same owner");
  bad("wrong bank/double-buffered entry",a,["P"],["A","B"],x=>edit(x,"J3","stopEntry.epFlags",3),"single-bank");
  bad("first IRQ ticket reports a different completion",a,["P"],["A"],x=>edit(x,"J2","firstIrqTicket",11,1),"first IRQ ticket");
  bad("stop left interface active despite successful SET0",a,["P"],["A"],x=>{op(x,"alt0.stopped").dataHex="01";},"raw reply");
  bad("blocked report uses fabricated zero unresolved evidence",a,["P","A"],["B"],x=>edit(x,"J3","fenceOwnedMask",0),"lacks measured");
  bad("blocked target secretly arms again",a,["P","A"],["B","S"],x=>edit(x,"J3","nArm",66),"no new arm");
  bad("blocked SET1 misleading ACK instead of real PIPE",c,["P","A"],["B","guard"],x=>{op(x,"blocked.set1").rc=0;},"actual libusb rc");
  bad("blocked SET1 increments arm despite real PIPE",c,["P","A"],["B","guard"],x=>edit(x,"blockedProbe","nArm",66),"must preserve");
  bad("stock claims cancellation by a cleared flag",b,["P","A"],["R","S"],x=>edit(x,"J3","lastStopDisposition",3),"actual COMPLETED");
  bad("no exact terminal consumption",b,["P","A"],["R","S"],x=>edit(x,"J3","terminalConsumedTicket",0),"terminalConsumedTicket");
  bad("claimed old retirement with stale queue refs",b,["P","A"],["R","S"],x=>edit(x,"J3","fenceOldRefs",1),"fenceOldRefs");
  bad("claimed old retirement with both bank halves unresolved",b,["P","A"],["R","S"],x=>edit(x,"J3","fenceOwnedMask",2),"fenceOwnedMask");
  bad("fresh activation ordinal before retirement",b,["P","A","R"],["S"],x=>edit(x,"J4","activeStartOrd",204),"not after old fence");
  bad("fresh start reuses old terminal ticket",b,["P","A","R"],["S"],x=>edit(x,"J4","firstTicket",74),"not after old fence");
  bad("fresh SET1 reused epoch",b,["P","A","R"],["S"],x=>edit(x,"J4","lastEpoch",1),"exact fresh epoch");
  bad("fresh capture contains one old-band packet",b,["P","A","R"],["S"],x=>{
    const y=op(x,"burst.fresh");y.bufferHex=packetHex(1,0)+y.bufferHex.slice(192);
  },"packet 0 epoch");
  bad("proper fresh bytes but wrong foreground completion ticket",b,["P","A","R"],["S"],x=>edit(x,"J5","firstConsumedTicket",76),"consumed ticket");
  bad("stale epoch completion after fence",b,["P","A","R"],["S"],x=>edit(x,"J5","lateOldEvents",1),"late old events");
  bad("precommitted duplicate challenge",a,["provenance"],["binding","P"],x=>{x.plan.tags.J2[1]=x.plan.tags.J2[0];},"reused challenge");
  bad("physical device reset between captures",b,["P","A","R"],["S"],x=>edit(x,"J4","busResetSeq",3),"same device boot/config");
  bad("record late cleanup fault without erasing demonstrated start",b,["P","A","R","S"],["finish","guard"],x=>edit(x,"J6","faultBits",2),"final sticky fault");
  bad("native early-guard branch missing in build proof",b,["P","A","R","S"],["provenance"],x=>{x.receipt.build.linkedEarlyGuard=false;},"linkedEarlyGuard");
  out("Self-test complete: 3 synthetic receipt shapes, "+total+" intended negative receipts; no hardware I/O.");
}
function readProjection(raw){
  try{
    const x=JSON.parse(raw);
    ck(x?.plan&&x?.receipt,"missing projected plan/receipt");
    return x;
  }catch(first){
    const lines=raw.trim().split("\n");
    if(lines.length!==2)throw first;
    const [a,b]=lines.map(JSON.parse);
    ck(a.kind==="plan"&&b.kind==="receipt"&&a.plan&&b.receipt,"not projected T040 JSONL");
    if(a.us!==undefined)eq(a.us,a.plan.us,"pre-sent envelope clock");
    if(b.us!==undefined)eq(b.us,b.receipt.us,"terminal envelope clock");
    return {plan:a.plan,receipt:b.receipt};
  }
}
function cli(args,read,sha,write) {
  const [cmd,m,o,artifact]=args;
  ck((args.length===3&&cmd==="self-test")||(args.length===4&&["verify","example"].includes(cmd)),
    "usage: T040-checker.cjs self-test RELEASE.json ORACLE.json | {verify RELEASE.json ORACLE.json RECEIPT.json | example RELEASE.json ORACLE.json blocked|restart|blocked-probe}");
  const f=pinned(read(m),read(o),sha);
  if(cmd==="self-test"){selftest(f,write);return 0;}
  if(cmd==="example"){
    ck(["blocked","restart","blocked-probe"].includes(artifact),"unknown synthetic example");
    write(JSON.stringify(example(f,artifact)));return 0;
  }
  const x=readProjection(read(artifact)), out=verdict(x.plan,x.receipt,f);
  write(JSON.stringify(out,null,2));
  return ["binding","provenance","guard","P","A","finish"].every(k=>out[k]?.status==="MATCH")?0:1;
}
if(typeof require==="function"&&typeof module==="object"&&require.main===module){
  try{
    const fs=require("node:fs"), c=require("node:crypto");
    process.exitCode=cli(process.argv.slice(2),p=>fs.readFileSync(p,"utf8"),
      s=>c.createHash("sha256").update(s).digest("hex"),console.log);
  }catch(e){console.error("NOT PROVEN — "+e.message);process.exitCode=1;}
}
