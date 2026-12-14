// O001/T073 — offline only. A normalized view is never native provenance.
"use strict";
const RELEASE="345a3e48387c8918b0e913e00290c7017045e0e380901280428368913ceca245";
const ORACLE="1f8489161ad0ed8d1fafff4e262de538a8ab05008c4b1278f04d5c1aee8be39b";
const P1_RELEASE="e908a0de85089ecb7feee028d49c72f205284f59568f5c9b5aecc8b9d65714b3";
const P1_ORACLE="75910e4d4e3feb6c3a4b025b331f8309f3883800f9cc8da69c2969fd1cea6f95";
const WAIT=250000, SIZE=96, SLOTS=64, GET_CFG="8008000000000100", GET_ALT="810a000001000100";
const ID={path:"3-1",bus:3,vid:"cafe",pid:"4009",bcdDevice:"0302",config:1,speed:"FS",
  serial:"5044187858B16B0C",product:"MiniMIDI V2 PCM IN YD p1g1"};
const ZERO={path:"3-2",bus:3,vid:"2e8a",pid:"000c",serial:"5044466888A8CC1C"};
const demand=(v,m)=>{if(!v)throw Error(m);};
const eq=(a,b,m)=>demand(a===b,m+": expected "+String(b)+"; got "+String(a));
const same=(a,b,m)=>eq(JSON.stringify(a),JSON.stringify(b),m);
const fields=(a,b,ks,m)=>ks.forEach(k=>eq(a?.[k],b?.[k],m+"."+k));
const number=x=>Number.isSafeInteger(x)&&x>=0;
const clock=(a,b,m)=>demand(number(a)&&number(b)&&a<=b,m+" host clock");
const positive=x=>number(x)&&x>0;
const hex=s=>typeof s==="string"&&s.length%2===0&&/^[0-9a-f]*$/.test(s);
const digest=s=>typeof s==="string"&&/^[0-9a-f]{64}$/.test(s);
const bytes=s=>{demand(hex(s),"noncanonical byte hex");return Uint8Array.from(s.match(/../g)||[],t=>parseInt(t,16));};
const hh=x=>x.toString(16).padStart(2,"0");
const le16=x=>hh(x&255)+hh((x>>>8)&255);
const canonical=s=>s.replace(/\s/g,"").toLowerCase();
const word64=(s,k)=>(BigInt(s[k+"Hi"])<<32n)|BigInt(s[k+"Lo"]);
const word16=(s,k)=>{demand(typeof s==="string"&&/^[0-9A-F]{4}$/.test(s)&&s!=="0000","missing/zero/invalid tag "+k);return parseInt(s,16);};
const packet1=p=>Array.from({length:48},(_,i)=>le16(0x8000|((48*p+i)&0xfff))).join("");
const GRANT=k=>"405e"+le16(k)+"01020000";
const G=j=>"c051"+le16(j)+"01028000";
const J=j=>"c050"+le16(j)+"01000001";
const ALT=i=>"010b"+le16(i)+"01000000";

function frozen(release,oracle,p1release,p1oracle,sha){
  for(const [text,h] of [[release,RELEASE],[oracle,ORACLE],[p1release,P1_RELEASE],[p1oracle,P1_ORACLE]])eq(sha(text),h,"exact frozen input digest");
  const m=JSON.parse(release), o=JSON.parse(oracle), po=JSON.parse(p1oracle);
  eq(m.files["architect/T069-p1g1.json"],ORACLE,"release machine-oracle link");
  eq(m.inherited["architect/T034-pcm1.json"],P1_ORACLE,"inherited machine-oracle link");
  eq(o.receiptLE32.length,32,"G1S1 words");eq(po.snapLE32.length,64,"P1S1 words");
  const device=canonical(o.deviceHex), cfg=o.configBlocks.map(r=>canonical(r[1])).join("");
  eq(cfg,po.configBlocks.map(r=>canonical(r[1])).join(""),"unchanged T034 config");
  same(o.clockControls,po.clockControls,"unchanged T034 clock");
  const sample=Array.from({length:64},(_,i)=>packet1(i)).join("");
  eq(sample.length/2,o.expectedBytes,"burst length");eq(sha(bytes(sample)),o.epoch1P_SHA256,"independent e1 burst digest");
  eq(o.epoch1P_SHA256,JSON.parse(p1release).expected6144ByteBurstSHA256["1"],"same expected epoch-1 data");
  return {o,po,device,cfg};
}
function decode(s,keys,magic,label){
  const b=bytes(s);eq(b.length,keys.length*4,label+" length");
  const d=new DataView(b.buffer), n=Object.fromEntries(keys.map((k,i)=>[k,d.getUint32(4*i,true)]));
  eq(d.getUint32(0,true),magic,label+" magic");
  return n;
}
const banks=["ticket","epoch","p","bank","len","bankCtrl16","epFlags","bufStatus"];
const first=["activeStartOrd","firstArmOrd","firstTicket","firstEpoch","firstP","firstLen","firstSampleBits"];
const fstDone=[...first,"firstIrqTicket","firstConsumedTicket","firstIrqOrd","firstConsumedOrd"];
const fence=["fenceOwnedMask","fenceBufStatus","fenceOldRefs"];
const terminalFields=["terminalTicket","terminalIrqTicket","terminalConsumedTicket","cancelAckTicket"];
const stopMeta=["lastStopDisposition","lastStopEpoch","stopEntryOrd","fenceOrd","stopHwOwnedMask","stopRefsAtEntry",...fence,...terminalFields];
const zeros=(s,ks,l)=>ks.forEach(k=>eq(s[k],0,l+"."+k));
const zeroBank=(s,what,l)=>zeros(s,banks.map(k=>what+"."+k),l);
function p1(data,f,tag,label){
  const s=decode(data,f.po.snapLE32,0x31533150,label);
  eq(s.challenge16,tag,label+" echo");eq(s.effectiveConfig,1,label+" configuration");
  demand(s.busResetSeq>0&&s.mountSeq>0&&word64(s,"uptimeUs")>0n,label+" zero boot/mount/time");
  zeros(s,["reserved0","reserved1"],label);
  for(const k of ["activeStartOrd","firstArmOrd","firstIrqOrd","firstConsumedOrd","stopEntryOrd","fenceOrd"])
    demand(s[k]<=s.eventOrdinal,label+" invalid recorded ordinal "+k);
  return s;
}
function g1(data,f,tag,label){
  const s=decode(data,f.o.receiptLE32,0x31533147,label);
  eq(s.echoJ,tag,label+" echo");eq(s.effectiveConfig,1,label+" configuration");
  demand(word64(s,"cookie")!==0n&&word64(s,"nowUs")>0n&&s.observerResetEpoch>0&&s.p1BusResetSeq>0&&s.p1MountSeq>0,label+" missing boot/counter anchor");
  return s;
}
function mapTags(p){
  const a={}, roles=["G0","G1","J0","J1","J2","J3"], pool=[];
  const k=word16(p.K,"K");pool.push(k);
  for(const role of roles){
    const t=p.tags?.[role];
    demand(Array.isArray(t)&&(role==="J2"||role==="J3"?t.length<=20:t.length===1),"bad planned "+role+" count");
    a[role]=t.map(s=>word16(s,role));pool.push(...a[role]);
  }
  demand(new Set(pool).size===pool.length,"reused grant/read challenge");
  return {k,...a};
}
function hold(p,r,f){
  const b=r.binding, h=b?.handle, q=b?.before, z=b?.after;
  demand(typeof h==="string"&&h.length&&typeof b.instance==="string"&&b.instance.length,"missing one held instance/handle");
  clock(p.us,b.openUs,"flushed plan→open");clock(b.openUs,b.closeUs,"open→close");clock(b.closeUs,r.us,"close→receipt");
  demand(b.openUs<b.closeUs,"empty hold");
  for(const x of [q,z]){
    fields(x,ID,Object.keys(ID),"independent exact identity");
    eq(x.instance,b.instance,"actual bound instance");demand(positive(x.address)&&x.address<=127,"USB device address");
    eq(x.descriptorHex,f.device+f.cfg,"binary device/config");
    fields(x.probe,ZERO,Object.keys(ZERO),"exact Zero probe");
  }
  fields(z,q,["address","nodeInstance","instance"],"one same USB instance");
  demand(typeof q.nodeInstance==="string"&&q.nodeInstance.length>0,"missing exact usbfs node identity");
  same(q.probe,z.probe,"Zero unchanged");
  return h;
}
function checkControl(x,setup,expect,at){
  eq(x?.kind,"control",at+" kind");eq(x.setupHex,setup,at+" raw setup");
  demand(hex(x.dataHex)&&x.dataHex.length===2*x.actualLength,at+" actual length/raw bytes");
  demand(x.error===undefined||x.error===null,at+" API error");
  eq(x.rc,expect.length/2,at+" libusb rc");eq(x.actualLength,expect.length/2,at+" length");
  eq(x.dataHex,expect,at+" bytes");return x;
}
function readCtrl(x,setup,n,at){
  demand(hex(x?.dataHex)&&x.dataHex.length===n*2,at+" missing complete raw reply");
  return checkControl(x,setup,x.dataHex,at).dataHex;
}
function setAlt(x,a,at){
  eq(x?.kind,"set-alt",at+" kind");eq(x.call,"libusb_set_interface_alt_setting",at+" API");
  eq(x.interface,1,at+" AS number");eq(x.alt,a,at+" actual argument");eq(x.rc,0,at+" libusb return");
  eq(x.setupHex,ALT(a),at+" expected setup from actual API arguments (not a bus scrape)");
  demand(x.error===undefined||x.error===null,at+" API error");return x;
}
function owner(r,handle,limit){
  const own=r.owners;
  demand(Array.isArray(own),"missing individual ownership results");
  demand(own.every(x=>x.handle===handle&&number(x.us)&&x.us>=r.binding.openUs&&x.us<=r.binding.closeUs),"unbound/out-of-window owner operation");
  demand(own.every((x,i)=>i===0||x.us>=own[i-1].us),"ownership order regressed");
  const before=own.filter(x=>x.us<=limit);
  demand(before.length>=4,"both raw driver states and claims required before grant");
  demand(own.every(x=>["driver","claim","release","attach","detach"].includes(x.op)),"unknown ownership operation");
  const ds=before.filter(x=>x.op==="driver"), cs=before.filter(x=>x.op==="claim");
  const allClaims=own.filter(x=>x.op==="claim");
  same(allClaims.map(x=>[x.interface,x.rc]),[[0,0],[1,0]],"exactly one successful AC0 then AS1 claim");
  eq(cs.length,2,"both claims before grant");
  for(const a of cs){const d=ds.filter(x=>x.interface===a.interface&&x.us<=a.us).at(-1);eq(d?.rc,0,"interface "+a.interface+" not kernel-owned just before claim");}
  demand(!own.some(x=>x.op==="attach"||x.op==="detach"),"no detach/reattach in this default release");
  demand(!before.some(x=>x.op==="release"),"interface released before grant");
  demand(r.binding.concurrentAlsa===false,"parallel ALSA not excluded by receipt");
  return {claimsUs:cs[1].us, releases:own.filter(x=>x.op==="release")};
}
function isoBytes(iso){
  eq(iso.kind,"iso","ISO journal kind");eq(iso.endpoint,0x81,"ISO endpoint");
  eq(iso.submitRc,0,"ISO submission result");eq(iso.transferStatus,0,"transfer terminal status");
  eq(iso.callbackCount,1,"one terminal callback");eq(iso.unreaped,false,"no retained unreaped transfer");
  eq(iso.cancelled,false,"successful exact burst not cancelled");
  clock(iso.startUs,iso.submitUs,"submit");clock(iso.submitUs,iso.callbackUs,"callback");
  clock(iso.callbackUs,iso.pumpEndUs,"event-pump return");clock(iso.pumpEndUs,iso.endUs,"ISO receipt");
  demand(typeof iso.burstId==="string"&&iso.burstId.length>0,"missing burst ID");
  eq(iso.slots?.length,64,"exact native packet descriptor count");
  for(const [i,s] of iso.slots.entries()){
    eq(s.burstId,iso.burstId,"slot "+i+" burst link");eq(s.slot,i,"slot index");
    eq(s.offset,i*SIZE,"slot "+i+" offset");eq(s.status,0,"slot "+i+" native status");
    eq(s.requestedLength,SIZE,"slot "+i+" requested");eq(s.actualLength,SIZE,"slot "+i+" actual length");
    eq(s.capturedLength,SIZE,"slot "+i+" captured length");eq(s.dataHex,packet1(i),"slot "+i+" exact e1 bytes");
  }
  return {slots:64,bytes:6144};
}
function arm(s,which,p,t,l){
  eq(s[which+".ticket"],t,l+" ticket");demand(t>0,l+" zero ticket");
  for(const [k,v] of Object.entries({epoch:1,p,bank:0,len:96,epFlags:1,bufStatus:0}))eq(s[which+"."+k],v,l+"."+k);
  const c=s[which+".bankCtrl16"];demand(c<=0xffff&&(c&0x87ff)===0x8460,l+" missing actual AVAIL|FULL len96");
}
function bridge(s,g,l){
  eq(s.busResetSeq,g.p1BusResetSeq,l+" reset anchor");eq(s.mountSeq,g.p1MountSeq,l+" mount anchor");eq(s.effectiveConfig,g.effectiveConfig,l+" configuration anchor");
}
function checkGate(c,f,t){
  let i=0;
  // Identity GETs are allowed only before the fixed clock/alt/gate sequence.
  const seen=new Set();
  while(c[i]?.kind==="control"&&c[i].setupHex?.startsWith("8006")){
    const a=bytes(c[i].setupHex), id=a[2], type=a[3], index=a[4]|a[5]<<8, ask=a[6]|a[7]<<8;
    eq(a.length,8,"descriptor setup bytes");
    let want;
    if(type===1||type===2){eq(id,0,"descriptor index");eq(index,0,"descriptor wIndex");want=type===1?f.device:f.cfg;}
    else {
      eq(type,3,"descriptor kind");const s=f.o.strings[id];demand(s!==undefined,"unexpected string descriptor");
      eq(index,id?0x0409:0,"string language");
      const body=id===0?"0904":Array.from(s,x=>le16(x.charCodeAt(0))).join("");
      want=hh(2+body.length/2)+"03"+body;
    }
    const key=type+"/"+id;demand(!seen.has(key),"duplicate identity read");seen.add(key);
    demand(ask>=want.length/2,"short descriptor request");checkControl(c[i],c[i].setupHex,want,"identity GET");i++;
  }
  const firstOwnedOp=checkControl(c[i++],GET_CFG,"01","GET_CONFIGURATION");
  for(const [label,setup,data] of f.o.clockControls)checkControl(c[i++],canonical(setup),canonical(data),label);
  checkControl(c[i++],GET_ALT,"00","pre-grant alt0");
  const j0=p1(readCtrl(c[i++],J(t.J0[0]),256,"J0"),f,t.J0[0],"J0");
  zeros(j0,["asAlt","lastEpoch","nArm","preloadCount","nHwComplete","nSwConsumed","nProvenCancel","nQueuedRefs","lastIrqTicket","lastConsumedTicket",
      "lateOldEvents","faultBits","nAmbiguous",...stopMeta,...fstDone],"J0 pristine");
  zeroBank(j0,"live","J0");zeroBank(j0,"stopEntry","J0");
  const g0=g1(readCtrl(c[i++],G(t.G0[0]),128,"G0"),f,t.G0[0],"G0");
  zeros(g0,["gateState","firstFailure","runK","grantSetupSeq","terminalTicket","consumeSetupSeq","grantOrd","consumeOrd",
    "setupUsLo","setupUsHi","terminalUsLo","terminalUsHi","consumeUsLo","consumeUsHi","p1ArmsAtTerminal","p1ArmsAtConsume","p1StartOrd","p1FirstTicket","matchedFlags","unsafeHistory"],"G0 closed");
  const s=g0.currentSetupSeq;demand(s>0&&s<=0xfffffffc,"G0 setup sequence lacks headroom");
  bridge(j0,g0,"J0/G0");demand(word64(j0,"uptimeUs")<=word64(g0,"nowUs"),"J0 after G0 target time");
  const grant=checkControl(c[i++],GRANT(t.k),"","one GRANT");
  eq(grant.timeoutMs,250,"literal GRANT timeout");eq(grant.requestedLength,0,"actual GRANT no-data length");
  const set=setAlt(c[i++],1,"immediate SET1");
  const g=g1(readCtrl(c[i++],G(t.G1[0]),128,"G1 first SETUP after SET1"),f,t.G1[0],"G1");
  fields(g,g0,["cookieLo","cookieHi","observerResetEpoch","p1BusResetSeq","p1MountSeq","effectiveConfig","preGrantDenied"],"stable G0/G1");
  for(const [k,v] of Object.entries({currentSetupSeq:s+3,grantSetupSeq:s+1,terminalTicket:s+1,consumeSetupSeq:s+2,
      gateState:3,runK:t.k,firstFailure:0,unsafeHistory:0,matchedFlags:0x3f,grantOrd:1,consumeOrd:2,p1ArmsAtTerminal:0,p1ArmsAtConsume:0}))
    eq(g[k],v,"G1."+k);
  const a=word64(g,"setupUs"), b=word64(g,"terminalUs"), ctime=word64(g,"consumeUs");
  demand(a>=word64(g0,"nowUs")&&a>0n&&a<=b&&b<=ctime&&ctime<=word64(g,"nowUs"),"G1 target time/order");
  demand(b-a<250000n&&ctime-a<250000n,"absolute grant SETUP→terminal/consume deadline expired");
  checkControl(c[i++],GET_ALT,"01","active alt1");
  const j=p1(readCtrl(c[i++],J(t.J1[0]),256,"J1"),f,t.J1[0],"J1");
  bridge(j,g,"J1/G1");demand(word64(g,"nowUs")<=word64(j,"uptimeUs")&&word64(j0,"uptimeUs")<word64(j,"uptimeUs"),"G1/J1 target time");
  for(const [k,v] of Object.entries({asAlt:1,lastEpoch:1,nArm:1,preloadCount:1,firstEpoch:1,firstP:0,firstLen:96,firstSampleBits:0x8000,activeStartOrd:g.p1StartOrd,firstTicket:g.p1FirstTicket}))eq(j[k],v,"J1 first activation "+k);
  zeros(j,["faultBits","nAmbiguous","lateOldEvents","nQueuedRefs","nHwComplete","nSwConsumed","nProvenCancel",
    "lastIrqTicket","lastConsumedTicket","firstIrqOrd","firstConsumedOrd","firstIrqTicket","firstConsumedTicket",...stopMeta],"J1 pre-ISO");
  zeroBank(j,"stopEntry","J1");demand(j.activeStartOrd>0&&j.activeStartOrd<j.firstArmOrd,"start before real first arm");
  arm(j,"live",0,j.firstTicket,"J1 actual p0 bank");
  return {j0,j,g,grant,set,firstOwnedOp,j1op:c[i-1],next:i,observed:{K:t.k,grantSeq:s+1,consumeSeq:s+2,firstTicket:j.firstTicket,setupToConsumeUs:Number(ctime-a)}};
}
function stopWitness(c,i,gate,iso,f,t){
  const {j, g}=gate, prev={s:j};
  const keep=(s,at)=>{
    bridge(s,g,at);demand(s.eventOrdinal>=prev.s.eventOrdinal&&word64(s,"uptimeUs")>word64(prev.s,"uptimeUs"),at+" host-visible target time/ordinals");
    fields(s,j,first,at+" original first packet");eq(s.lastEpoch,1,at+" old epoch");prev.s=s;
  };
  const polled=(role,n)=>c[i]?.kind==="control"&&c[i].setupHex===J(t[role][n]??0);
  let num=0, j2, at2;
  while(num<t.J2.length&&polled("J2",num)){
    const x=c[i++];at2??=x.startUs;
    const tag=t.J2[num++], s=p1(readCtrl(x,J(tag),256,"J2"),f,tag,"J2");
    demand(at2>=iso.pumpEndUs&&x.endUs-at2<=WAIT,"J2 before callback/pump completion or outside 250 ms");
    keep(s,"J2");eq(s.asAlt,1,"J2 actual old alt");zeros(s,["faultBits","nAmbiguous","lateOldEvents",...stopMeta],"J2 clean old state");j2=s;
  }
  demand(j2,"no live J2 p64 observation");
  arm(j2,"live",64,j2["live.ticket"],"J2 p64");
  for(const [k,v] of Object.entries({nArm:65,preloadCount:65,nHwComplete:64,nSwConsumed:64,nProvenCancel:0,nQueuedRefs:0,firstIrqTicket:j.firstTicket,firstConsumedTicket:j.firstTicket}))eq(j2[k],v,"J2."+k);
  demand(j2.firstArmOrd<j2.firstIrqOrd&&j2.firstIrqOrd<j2.firstConsumedOrd&&j2.firstTicket<j2.lastIrqTicket&&j2.lastIrqTicket===j2.lastConsumedTicket&&j2.lastConsumedTicket<j2["live.ticket"],"J2 completed prefix/ticket ordering");
  const stop=setAlt(c[i++],0,"sole SET0");checkControl(c[i++],GET_ALT,"00","stopped alt0");
  let j3;num=0;
  while(num<t.J3.length&&polled("J3",num)){
    const x=c[i++], tag=t.J3[num++], s=p1(readCtrl(x,J(tag),256,"J3"),f,tag,"J3");
    demand(x.endUs-stop.startUs<=WAIT,"J3 outside stop deadline");
    if(j3)eq(j3.lastStopDisposition,1,"no new J3 after terminal");
    keep(s,"J3");eq(s.asAlt,0,"J3 actual stopped alt");
    if(j3)for(const k of ["stopEntryOrd","stopHwOwnedMask","stopRefsAtEntry",...banks.map(k=>"stopEntry."+k)])eq(s[k],j3[k],"J3 immutable stop entry "+k);
    j3=s;
  }
  demand(j3,"no actual stop-entry snapshot");eq(j3.lastStopEpoch,1,"stop epoch");
  arm(j3,"stopEntry",64,j2["live.ticket"],"J3 actual entry");
  eq(j3.stopHwOwnedMask,1,"entry actual hardware owned");eq(j3.stopRefsAtEntry,0,"entry has no queued reference");
  demand(j2.eventOrdinal<j3.stopEntryOrd,"stop entry not after pre-stop snapshot");
  fields(j3,j2,fstDone,"retained p0 completion");
  return {j2,j3,stop,next:i,observed:{p:64,ticket:j2["live.ticket"]}};
}
function retired(a,blocked){
  const s=a.j3, k=a.observed.ticket;
  eq(s.lastStopDisposition,blocked?4:2,blocked?"explicit RETIRE_BLOCKED":"positive COMPLETED");
  demand(s.stopEntryOrd<s.fenceOrd,"terminal fence order");
  zeros(s,["faultBits","nAmbiguous","lateOldEvents","nProvenCancel","cancelAckTicket"],"terminal clean");
  eq(s.nArm,65,"no new arm");eq(s.preloadCount,65,"no new preload");
  if(!blocked){
    zeros(s,[...fence,"nQueuedRefs"],"retired refs");zeroBank(s,"live","retired bank");
    eq(s.nHwComplete,65,"retired IRQ counts");eq(s.nSwConsumed,65,"retired consume counts");
    for(const f of [...terminalFields.slice(0,3),"lastIrqTicket","lastConsumedTicket"])eq(s[f],k,"positive old "+f);
  }else{
    demand((s.fenceOwnedMask|s.fenceBufStatus|s.fenceOldRefs)!==0&&s.fenceOwnedMask<=1&&s.fenceBufStatus<=1&&s.fenceOldRefs<=4&&s.nQueuedRefs<=4,"no explicit unresolved old bank/ref");
    demand(s.nHwComplete>=64&&s.nHwComplete<=65&&s.nSwConsumed>=64&&s.nSwConsumed<=s.nHwComplete,"blocked old accounting");
    zeros(s,terminalFields,"not a positive terminal");
    if(s["live.ticket"])for(const f of ["ticket","epoch","p","bank","len"])eq(s["live."+f],s["stopEntry."+f],"same blocked old owner "+f);
    else zeroBank(s,"live","no live bank record");
  }
  return {ticket:k,disposition:blocked?"RETIRE_BLOCKED":"COMPLETED"};
}
function verify(p,r,f){
  const out={origin:p?.origin??"unclassified",native:{status:"NOT PROVEN",reason:"offline predicates are not independently reviewed native provenance"},
    errors:r?.errors,residual:r?.residual};
  const layer=(k,fn)=>{try {const x=fn();out[k]={status:"MATCH",...(x?.observed?{observed:x.observed}:{})};return x;}
    catch(e){out[k]={status:"NOT PROVEN",reason:e.message};return null;}};
  const absent=(k,why)=>out[k]={status:"NOT EXERCISED",reason:why};
  const ops=Array.isArray(r?.ops)?r.ops:[], grants=ops.filter(z=>z.kind==="control"&&z.setupHex?.startsWith("405e")),
    set1s=ops.filter(z=>(z.kind==="set-alt"&&z.alt===1)||(z.kind==="control"&&z.setupHex===ALT(1))),
    bursts=ops.filter(z=>z.kind==="iso");
  const plan=layer("plan",()=>{
    demand(["synthetic-only","native"].includes(p.origin)&&p.origin===r.origin,"unqualified origin");
    eq(p.releaseSHA256,RELEASE,"T069 release");eq(p.oracleSHA256,ORACLE,"T069 oracle");
    eq(p.p1ReleaseSHA256,P1_RELEASE,"T034 release");eq(p.p1OracleSHA256,P1_ORACLE,"T034 oracle");
    demand(typeof p.candidate?.build==="string"&&digest(p.candidate?.uf2SHA256),"missing precommitted candidate reference");
    fields(p.profile,ID,Object.keys(ID),"planned exact profile");
    return mapTags(p);
  });
  const held=plan&&layer("binding",()=>hold(p,r,f));
  const boundOps=list=>{
    demand(held,"one held handle unavailable");let last=r.binding.openUs;
    for(const [i,z] of list.entries()){
      clock(last,z.startUs,"operation "+i);clock(z.startUs,z.endUs,"operation "+i);clock(z.endUs,r.binding.closeUs,"operation "+i);
      eq(z.handle,held,"operation "+i+" actual handle");last=z.endUs;
    } return true;
  };
  const rawOrder=held&&layer("rawOrder",()=>boundOps(ops));

  if(grants.length)layer("hostGrant",()=>{
    eq(grants.length,1,"one host grant only");demand(plan,"actual planned operation unavailable");boundOps(grants);
    const a=checkControl(grants[0],GRANT(plan.k),"","raw GRANT");eq(a.timeoutMs,250,"literal vendor OUT timeout");eq(a.requestedLength,0,"raw vendor OUT requested length");return {observed:{rc:a.rc}};
  });else absent("hostGrant","no actual grant record");
  if(set1s.length)layer("hostSET1",()=>{
    eq(set1s.length,1,"one host SET1 only");boundOps(set1s);
    const a=setAlt(set1s[0],1,"raw SET1");return {observed:{rc:a.rc}};
  });else absent("hostSET1","no actual SET1 record");
  const own=held&&layer("ownership",()=>owner(r,held,grants[0]?.startUs??r.binding.closeUs));
  const sample=bursts.length?layer("sampleBytes",()=>{eq(bursts.length,1,"exactly one ISO submission");return {observed:isoBytes(bursts[0])};}):null;
  if(!bursts.length)absent("sampleBytes","no ISO submission");
  const gate=layer("gate",()=>{
    demand(held&&own,"same-handle AC0/AS1 ownership not proven");
    demand(grants.length===1&&set1s.length===1,"exact one GRANT and SET1 required");
    const g=checkGate(ops,f,plan);
    boundOps(ops.slice(0,g.next));
    demand(own.claimsUs<=g.firstOwnedOp.startUs,"claims after configured class preflight");
    for(const x of own.releases)demand(x.us>g.j1op.endUs,"custody released mid-gate");
    return g;
  });
  const P=layer("P",()=>{
    demand(gate&&sample&&bursts[0]===ops[gate.next],"no one gated burst immediately after real J1");
    boundOps(ops.slice(0,gate.next+1));
    for(const x of own.releases)demand(x.us>bursts[0].endUs,"custody released mid-ISO");
    return {observed:sample.observed};
  });
  const hasStop=ops.some(x=>x.kind==="set-alt"&&x.alt===0);
  const A=hasStop?layer("A",()=>{
    demand(P,"gated exact PCM not demonstrated");
    const a=stopWitness(ops,gate.next+1,gate,bursts[0],f,plan);
    boundOps(ops.slice(0,a.next));
    for(const x of own.releases)demand(x.us>ops[a.next-1].endUs,"custody released during stop evidence");
    return a;
  }):null;
  if(!hasStop)absent("A","no optional paced SET0 sequence");
  const R=A?layer("R",()=>({observed:retired(A,false)})):null;
  const B=A?layer("B",()=>({observed:retired(A,true)})):null;
  if(!A){absent("R","no accepted armed p64 entry");absent("B","no accepted armed p64 entry");}
  layer("scope",()=>{
    eq(grants.length,1,"one GRANT");eq(set1s.length,1,"no second or unsafe SET1");eq(bursts.length,1,"one ISO burst");
    demand(Array.isArray(r.errors)&&!r.errors.length&&Array.isArray(r.residual)&&!r.residual.length,"original acquisition errors/residual retained");
    demand(rawOrder,"unattributed or out-of-order operation");
    demand(P,"no gated exact PCM");const next=hasStop?A?.next:gate.next+1;
    demand(number(next)&&next===ops.length,"missing stop evidence or leftover raw operations");
    if(hasStop)demand(R||B,"safe terminal not demonstrated");
    if(!R)demand(own.releases.length===0,"explicit release without clean old terminal");
    else if(own.releases.length){
      demand(r.binding.releaseAuthorized===true,"explicit cleanup not separately authorized");
      same(own.releases.map(x=>[x.interface,x.rc]),[[1,0],[0,0]],"exact AS then AC release");
    }
    return {};
  });
  return out;
}
if(typeof module!=="undefined") module.exports={frozen,verify};
if(typeof require==="function"&&typeof module!=="undefined"&&require.main===module){
  try{
    const fs=require("node:fs"), c=require("node:crypto"), read=x=>fs.readFileSync(x,"utf8");
    const [release,oracle,p1release,p1oracle,view]=process.argv.slice(2);
    demand(view,"usage: node T073-checker.cjs T069-release.json T069-p1g1.json T034-release.json T034-pcm1.json projection.json");
    const f=frozen(read(release),read(oracle),read(p1release),read(p1oracle),s=>c.createHash("sha256").update(s).digest("hex"));
    const {plan,receipt}=JSON.parse(read(view));
    console.log(JSON.stringify(verify(plan,receipt,f),null,2));
    // A structural report never grants native acceptance.
  }catch(e){console.error(e.message);process.exitCode=1;}
}
