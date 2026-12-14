// O001/T027: offline receipt verifier for exact O001-T023-v1. No device I/O.
const RELEASE_SHA = "297487434b3a7eb04b846f478d45cd0a6c3ec17939ae490d5eb1053af37e36a8";
const ORACLE_SHA = "d6916e08968164f248729c9ce1c3419f7f8b0d7d861779127de4826b26f95599";
const ID = {path:"3-1",vid:"cafe",pid:"4009",product:"MiniMIDI V2 Reentry YD r2v1",
  bcdDevice:"0201",config:1,serial:"5044187858B16B0C"};
const MAGIC = 0x31533252, HEADER = 164, ROW = 24, WAIT = 2000000, REOPEN = 10000000, QUIET = 250000;
const ck = (ok,why) => {if(!ok)throw Error(why);};
const equal = (a,b,where) => ck(a===b,where+": expected "+JSON.stringify(b)+", observed "+JSON.stringify(a));
const same = (a,b) => JSON.stringify(a)===JSON.stringify(b);
const t = a => Number.isSafeInteger(a)&&a>=0;
const upper = (s,n) => typeof s==="string"&&s.length===n&&/^[0-9A-F]+$/.test(s);
const hex = s => typeof s==="string"&&s.length>0&&s.length%2===0&&/^[0-9a-f]+$/.test(s);
const digest = s => typeof s==="string"&&s.length===64&&/^[0-9a-f]+$/.test(s);
const ascii = s => Array.from(s,v=>v.charCodeAt(0).toString(16).padStart(2,"0")).join("");
const fromHex = h => {ck(hex(h),"invalid byte hex");return Uint8Array.from(h.match(/../g),v=>parseInt(v,16));};
const asHex = a => Array.from(a,x=>x.toString(16).padStart(2,"0")).join("");
const eqFields = (a,b,k,where) => k.forEach(x=>equal(a?.[x],b?.[x],where+"."+x));
const nonempty = s => typeof s==="string"&&s.trim().length>0;
const noIssues = (a,where) => ck(Array.isArray(a)&&a.length===0,where+": "+JSON.stringify(a));
const allMatch = (x,y) => x.length===y.length&&x.every((v,i)=>v===y[i]);
const fail = (why) => {throw Error(why);};
const bytesEq = (a,b,at) => {
  ck(hex(a)&&hex(b),at+": missing or invalid byte hex");
  if(a===b)return;
  let p=0;while(p<Math.min(a.length,b.length)&&a.slice(p,p+2)===b.slice(p,p+2))p+=2;
  const show=x=>x.length>p?"0x"+x.slice(p,p+2):"end of record";
  fail(at+": byte "+p/2+" expected "+show(b)+", observed "+show(a)+" ("+b.length/2+" vs "+a.length/2+" bytes)");
};

// Portable SHA-256 for text input (the CLI uses Node crypto instead).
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
function inputs(release,oracle,sha=shaText) {
  equal(sha(release),RELEASE_SHA,"frozen T023 release SHA-256");
  equal(sha(oracle),ORACLE_SHA,"frozen T023 oracle SHA-256");
  const m=JSON.parse(release), o=JSON.parse(oracle);
  equal(m.release,"O001-T023-v1","release ID");equal(o.version,"T023-v1","oracle version");
  equal(m.sha256["T023-oracle.json"],ORACLE_SHA,"oracle manifest link");
  equal(o.headerLE32.length*4,HEADER,"header size");
  equal(o.snapshots.length,7,"snapshot stages");equal(o.rows6LE32.length,23,"oracle rows");
  return {m,o};
}
function loadCapture(s){
  const a=s.trim().split("\n").map(JSON.parse);
  ck(a.length===2&&a[0]?.kind==="plan"&&a[1]?.kind==="receipt",
    "expected flushed plan then terminal receipt; no missing/extra records");
  return {head:a[0], receipt:a[1], p:a[0].plan, e:a[1].evidence};
}
function planOK(c) {
  const {p,head,receipt}=c;
  ck(t(head.us)&&t(receipt.us)&&head.us<receipt.us,"plan/receipt host timestamps");
  ck(p?.candidate&&nonempty(p.candidate.build)&&digest(p.candidate.uf2Sha256),"unidentified candidate plan");
  eqFields(p.profile,ID,Object.keys(ID),"independent candidate profile");
  ck(upper(p.token,16)&&p.token!=="0000000000000000","ARM plan token not fresh-form nonzero uint64");
  ck(Array.isArray(p.nonces)&&p.nonces.length===7&&p.nonces.every(x=>upper(x,8))&&
     new Set(p.nonces).size===7,"seven distinct canonical planned challenges required");
  if(!c.syntheticBindingOmitted)validateDescriptor(p.descriptorHex);
}
function validateDescriptor(h) {
  const blob=fromHex(h), list=[];
  for(let i=0;i<blob.length;){
    const len=blob[i];ck(len>=2&&i+len<=blob.length,"truncated binary USB descriptor");
    list.push(Array.from(blob.slice(i,i+len)));i+=len;
  }
  const [d,c]=list;
  ck(d?.length===18&&d[1]===1&&allMatch(d.slice(8,14),[0xfe,0xca,0x09,0x40,0x01,0x02])&&d[17]===1,
     "descriptor is not Reentry 2 device identity");
  ck(c?.length>=9&&c[1]===2&&c[4]===4&&c[5]===1&&c[2]+256*c[3]===blob.length-18,"descriptor is not single four-interface config");
  const faces=list.filter(v=>v[1]===4).map(v=>[v[2],v[3],v[4],v[5],v[6]]);
  const want=[[0,0,1,2,2],[1,0,2,10,0],[2,0,0,1,1],[3,0,2,1,3]];
  ck(same(faces,want),"descriptor does not contain expected CDC/MIDI interfaces");
  ck(list.filter(v=>v[1]===4).filter(v=>v[2]===0||v[2]===2).every(v=>v[8]>0),"descriptor lacks Diagnostics/Music string indices");
  const eps=list.filter(v=>v[1]===5).map(v=>[v[2],v[3]&3,v[4]+256*v[5]]);
  ck(same(eps,[[0x81,3,8],[0x02,2,64],[0x82,2,64],[0x03,2,64],[0x83,2,64]]),"descriptor lacks expected CDC/MIDI endpoints");
}
function provenance(c,{m}) {
  planOK(c);
  ck(!c.syntheticBindingOmitted,"T026 local-socket sample has no native build/binding provenance");
  const {p,e}=c, b=e.build, l=e.load;
  const sourceIds=["nativeElfSHA256","buildManifestSHA256","descriptorSHA256"].filter(k=>p.candidate[k]!==undefined);
  for(const k of sourceIds)ck(digest(p.candidate[k]),"invalid independently pinned "+k);
  eqFields(b?.candidate,p.candidate,["build","uf2Sha256",...sourceIds],"linked build candidate");
  eqFields(l?.candidate,p.candidate,["build","uf2Sha256"],"load candidate");
  eqFields(b,m,["sdk","tinyusb","baseUsbdGitBlob","baseUsbdSHA256","derivedUsbdSHA256","marker","slice1HeaderSHA256"],"overlay manifest");
  equal(b.releaseSHA256,RELEASE_SHA,"linked release");
  equal(b.patchSHA256,m.sha256["T023-reset.patch"],"native overlay patch");
  equal(b.markerSite,"DCD_EVENT_BUS_RESET/post-usbd_reset/post-speed","linked marker location");
  equal(b.markerStrong,true,"linked marker strong");equal(b.fakeLinked,false,"native fake exclusion");
  equal(b.cdcPersistent,false,"native CDC FIFO policy");
  equal(b.osal,"pico","effective native OSAL");equal(b.stockUnchanged,true,"installed SDK unchanged");
  equal(b.t006RouterSessionUnchanged,true,"T006 Router/Session implementation unchanged");
  equal(b.tokenStorage,"boot-cleared-ram","ARM token storage");
  bytesEq(b.descriptorHex,p.descriptorHex,"linked descriptor bytes");
  for(const [x,fields] of [[b,["build","branch","object","elfUf2"]],[l,["verifyLoad","separateBoot"]]])
    for(const f of fields)ck(nonempty(x.refs?.[f]),"missing raw provenance receipt reference "+f);
  equal(l.verified,true,"verified load");equal(l.separateBoot,true,"separate boot");
  equal(l.bootInstance,e.epochs[0].parent.instance,"boot binds old epoch");
}
function wireSpec(o,p) {
  const spec=[];
  let epoch=0;
  const add=(role,body,read=null)=>spec.push({epoch,role,body,read});
  for(const s of o.steps){
    if(s.startsWith("host REMOVE/ADD"))epoch=1;
    else if(s.startsWith("quiet"))continue;
    else if(s.startsWith("READ ")){
      const j=Number(s[6]);add("cdc-tx",ascii("R "+p.nonces[j]+"\n"));add("cdc-rx",null,j);
    }else if(s==="ARM K"){
      add("cdc-tx",ascii("A "+p.token+"\n"));add("cdc-rx",ascii("K "+p.token+"\n"));
    }else{
      const m=/^MIDI TX ([0-9A-F]{6})(?: \/ RX ([0-9A-F]{6}))?$/.exec(s);
      ck(m,"unrecognized frozen step: "+s);
      add("midi-tx",m[1].toLowerCase());if(m[2])add("midi-rx",m[2].toLowerCase());
    }
  }
  equal(spec.length,26,"size of frozen wire dialogue");
  return spec;
}
function decode(h,o) {
  const a=fromHex(h), v=new DataView(a.buffer);
  ck(a.length>=HEADER,"short CDC header: "+a.length);
  const out=Object.fromEntries(o.headerLE32.map((x,i)=>[x,v.getUint32(4*i,true)]));
  equal(out.magic4,MAGIC,"CDC magic");ck(out.nrow<=32,"CDC nrow exceeds 32");
  equal(a.length,HEADER+ROW*out.nrow,"CDC frame byte length");
  out.rows=Array.from({length:out.nrow},(_,i)=>Array.from({length:6},(_,j)=>v.getUint32(HEADER+ROW*i+4*j,true)));
  return out;
}
function checkEpochs(c) {
  const {p,e,head,receipt}=c;
  ck(Array.isArray(e.epochs)&&e.epochs.length===2,"need old and fresh epochs");
  const [a,b]=e.epochs, seen=new Set();
  for(const [i,x] of e.epochs.entries()){
    ck(nonempty(x.parent.instance)&&t(x.parent.bus)&&x.parent.bus>0&&t(x.parent.address)&&x.parent.address>0&&x.parent.address<128,"invalid parent instance/address");
    for(const s of [x.parent,x.after]){
      eqFields(s,p.profile,Object.keys(ID),"epoch "+i+" profile");
      eqFields(s,x.parent,["bus","address","instance"],"epoch "+i+" stable snapshot");
      if(c.syntheticBindingOmitted)equal(s.descriptorHex,"synthetic","synthetic descriptor sentinel");
      else bytesEq(s.descriptorHex,p.descriptorHex,"epoch "+i+" descriptor bytes");
    }
    equal(x.strings?.diagnostics,"Diagnostics","CDC string");
    equal(x.strings?.music,"Music","Music string");
    ck(nonempty(x.refs?.bindings)&&nonempty(x.refs?.descriptors),"raw binding/descriptor refs required");
    for(const [role,iface,driver] of [["midi","3-1:1.2","snd-usb-audio"],["cdc","3-1:1.0","cdc_acm"]]){
      const f=x.streams?.[role];
      ck(f&&nonempty(f.id)&&!seen.has(f.id),"reused/missing handle-open ID: "+role);
      seen.add(f.id);
      equal(f.parentInstance,x.parent.instance,"handle parent");
      if(c.syntheticBindingOmitted)ck(f.node?.startsWith("/synthetic/")&&f.sysfs?.startsWith("/synthetic/"),"not a marked local socket");
      else{
        equal(f.interface,iface,"active "+role+" interface");equal(f.driver,driver,"native "+role+" driver");
        ck(nonempty(f.node)&&f.sysfs?.includes("/3-1/"+iface+"/"),"no matching endpoint ancestry: "+role);
      }
      ck(t(f.openUs)&&t(f.closeUs)&&head.us<=f.openUs&&f.openUs<f.closeUs&&f.closeUs<=receipt.us,"handle lifetime: "+role);
    }
    ck(x.streams.midi.node!==x.streams.cdc.node,"CDC is not a separate endpoint");
  }
  ck(a.parent.instance!==b.parent.instance,"parent instance reused after reentry");
  ck(Math.max(...Object.values(a.streams).map(f=>f.closeUs))<=
     Math.min(...Object.values(b.streams).map(f=>f.openUs)),"old handles not closed before fresh opens");
}
function physicalWire(c,{o}) {
  planOK(c);checkEpochs(c);
  const {p,e,head,receipt:r}=c;
  const want=wireSpec(o,p), frames=e.events;
  noIssues(e.transportErrors,"transport errors");
  noIssues(e.residual,"unsolicited/partial/trailing data");
  equal(frames.length,want.length,"wire record count");
  ck(Array.isArray(r.io)&&Array.isArray(r.frameLinks)&&r.frameLinks.length===frames.length,"missing raw syscall links");
  let previous=head.us;
  for(const s of r.io){
    ck(t(s.startUs)&&t(s.us)&&s.startUs>=previous&&s.us>=s.startUs&&s.us<=r.us,"raw syscall order");
    ck(s.op==="cut-old-poll" ? t(s.flags) : (s.op==="read"||s.op==="write")&&t(s.requested)&&s.requested>0,"invalid raw operation");
    previous=s.us;
  }
  const consumed=new Set(), snapshots=[];
  const onlyEagain=s=>s.op==="read"&&s.count===null&&s.errno===11&&!s.hex&&!s.actualHex;
  const aux = s => {
    if(onlyEagain(s))return true;
    const c=r.cut, m=frames[15];
    if(!c||s.epoch!==0||s.startUs<m.us||s.us>c.oldClosedUs||
       !["marker-wait-old","marker-to-old-close"].includes(s.stage))return false;
    // Negative readiness and EOF corroborate local closure only; never events.
    if(s.op==="cut-old-poll")return (s.flags&24)!==0&&(s.flags&32)===0&&!s.hex&&!s.actualHex;
    if(s.op!=="read"||s.hex||s.actualHex)return false;
    if(s.count===0&&s.errno===undefined)return true;
    return s.stage==="marker-to-old-close"&&s.count===null&&[5,19,108].includes(s.errno)&&
      nonempty(c.expectedOldCloseError)&&s.error===c.expectedOldCloseError;
  };
  const validateRawHandle=(s)=>{
    ck(s.epoch===0||s.epoch===1,"unknown raw I/O epoch");
    ck(/^(midi|cdc)-(tx|rx)$/.test(s.role),"unknown raw role");
    equal(s.op==="cut-old-poll"?"read":s.op,s.role.endsWith("-tx")?"write":"read","syscall direction");
    const f=e.epochs[s.epoch].streams[s.role.split("-")[0]];
    equal(s.handle,f.id,"raw syscall handle");
    ck(f.openUs<=s.startUs&&s.us<=f.closeUs,"raw syscall outside handle lifetime");
  };
  for(const s of r.io)validateRawHandle(s);
  let linkIndex=-1;
  for(const [i,x] of frames.entries()){
    const z=want[i], link=r.frameLinks[i], where="frame "+i+" "+z.role;
    equal(x.epoch,z.epoch,where+" epoch");equal(x.kind,z.role,where+" role");
    const h=e.epochs[z.epoch].streams[z.role.split("-")[0]];
    equal(x.handle,h.id,where+" handle");
    ck(t(x.us)&&x.us>=h.openUs&&x.us<=h.closeUs&&(i===0||x.us>=frames[i-1].us),where+" observation order");
    equal(link.eventIndex,i,where+" raw event index");ck(Array.isArray(link.segments)&&link.segments.length>0,where+" no raw segments");
    const tx=z.role.endsWith("-tx");
    if(tx)equal(link.segments.length,1,where+" no retries/short-write continuation");
    let bytes="",start,last;
    for(const seg of link.segments){
      const s=r.io[seg.ioIndex];
      ck(s&&t(seg.ioIndex)&&seg.ioIndex>linkIndex&&!consumed.has(seg.ioIndex),where+" wrong/reused raw index");
      for(let k=linkIndex+1;k<seg.ioIndex;k++)ck(aux(r.io[k]),where+" orphaned raw I/O index "+k);
      linkIndex=seg.ioIndex;consumed.add(seg.ioIndex);
      eqFields(s,{epoch:x.epoch,role:x.kind,handle:x.handle},["epoch","role","handle"],where+" raw");
      ck(!s.error&&s.errno===undefined&&t(s.count)&&s.count>0&&s.count<=s.requested,where+" I/O failure");
      equal(seg.bytes,s.count,where+" unaccounted partial/trailing raw bytes");
      equal(seg.offset??0,0,where+" unaccounted prefix");
      const data=tx?s.actualHex:s.hex;
      ck(hex(data)&&data.length===2*s.count,where+" raw byte count");
      if(tx){equal(s.requested,s.count,where+" short write");bytesEq(s.hex,data,where+" actual write");}
      bytes+=data;start??=s.startUs;last=s.us;
    }
    ck(last<=x.us&&(i===0||frames[i-1].us<=start),where+" frame attribution timing");
    equal(x.transferred,bytes.length/2,where+" frame byte count");
    bytesEq(x.hex,bytes,where+" bytes linked to raw");
    if(z.read===null)bytesEq(bytes,z.body,where+" frozen wire");
    else{
      const s=decode(bytes,o);
      equal(s.challenge,parseInt(p.nonces[z.read],16),"J"+z.read+" crossed/stale challenge");
      snapshots[z.read]=s;
    }
    if(!tx)ck(i>0&&frames[i-1].kind.endsWith("-tx")&&x.us-frames[i-1].us<=WAIT,where+" reply deadline");
  }
  for(let k=linkIndex+1;k<r.io.length;k++)ck(aux(r.io[k]),"unconsumed trailing raw I/O "+k);
  const marker=frames[15], j4=frames[16], j5=frames[23], j6tx=frames[24], j6=frames[25];
  const windows=[
    ["initial",0,Math.max(...Object.values(e.epochs[0].streams).map(f=>f.openUs)),frames[0].us],
    ["preJ6",1,j5.us,j6tx.us],
    ["final",1,j6.us,Math.min(...Object.values(e.epochs[1].streams).map(f=>f.closeUs))]
  ];
  for(const [id,ep,lo,hi] of windows){
    const q=e.quietWindows?.[id];
    ck(q&&q.epoch===ep&&q.state==="complete"&&q.requiredUs===QUIET&&t(q.startUs)&&t(q.endUs)&&
       lo<=q.startUs&&q.endUs<=hi&&q.endUs-q.startUs>=QUIET,"missing/short/misattributed "+id+" quiet window");
    ck(!r.io.some(s=>s.startUs<q.endUs&&s.us>=q.startUs&&!onlyEagain(s)),"nonquiet raw I/O in "+id);
  }
  return {snapshots,marker,j4,quietEnd:e.quietWindows.final.endUs};
}
function runtime(c,{o},w=null) {
  // A layer can report failure independently of lifecycle. Require raw-attributed wire.
  w??=physicalWire(c,{o});
  const all=w.snapshots,g=all[0].liveG;
  ck(g!==0&&g<0xffffffff,"old generation zero or would wrap");
  const num=(v)=>v==="g"?g:v==="g+1"?g+1:v;
  const u64=(s,k)=>(BigInt(s[k+"Hi"])<<32n)|BigInt(s[k+"Lo"]);
  const wantToken=BigInt("0x"+c.p.token);
  const fence=["resetQueued","resetApplied","mounts","appliedAtMount","onOrder",
    "lastQueueOrder","lastApplyOrder","mountOrder","admitOrder"];
  let upt=0n;
  for(const [i,s] of all.entries()){
    const at="J"+i, expected=o.snapshots[i];
    for(const [j,key] of o.snapshotColumns.entries())if(j>0)
      equal(s[({rx:"musicRX",tx:"musicTX"})[key]??key],num(expected[j]),at+" "+key);
    for(const k of ["intent","rev","enable"])equal(s[k],1,at+" Session "+k);
    for(const k of ["fault","slotFull","staleSinkCalls","cdcDiscardBytes"])equal(s[k],0,at+" "+k);
    equal(s.armG,i===0?0:g,at+" arm generation");
    ck(u64(s,"token")===(i===0?0n:wantToken),at+" full boot RAM token differs");
    const now=u64(s,"uptimeUs");ck(now>upt,at+" uptime regressed/stale/rebooted");upt=now;
    for(const [r,row] of s.rows.entries()){
      const want=o.rows6LE32[r].map(num);
      ck(allMatch(row,want),at+" row "+(r+1)+": expected "+JSON.stringify(want)+", observed "+JSON.stringify(row));
      if(i>0&&r<all[i-1].rows.length)ck(allMatch(row,all[i-1].rows[r]),at+" prior row mutated");
    }
    const [saved,replay,off,on]=["savedUs","replayUs","offUs","onUs"].map(k=>u64(s,k));
    if(i<4){
      ck([saved,replay,off,on].every(v=>v===0n),at+" unexpected pre-cut timestamps");
      for(const k of fence)equal(s[k],0,at+" pre-cut "+k);
    }else{
      ck(saved!==0n&&u64(all[3],"uptimeUs")<=saved&&saved===replay&&replay<=off&&off<on&&on<=now,at+" marker timestamp/replay/off/on order");
      ck(on-off>=1000000n&&on-off<=1500000n,at+" target off dwell outside 1–1.5 s");
      ck(s.resetQueued>=1&&s.resetQueued===s.resetApplied&&s.mounts===1&&s.appliedAtMount===s.resetApplied,at+" queued/applied/mount synchronization");
      ck(s.onOrder>0&&s.onOrder<s.lastQueueOrder&&s.lastQueueOrder<s.lastApplyOrder&&
         s.lastApplyOrder<s.mountOrder&&s.mountOrder<s.admitOrder,at+" reset→configure→admit ordinal fence");
      if(i>4){
        for(const k of ["savedUs","replayUs","offUs","onUs"])ck(u64(s,k)===u64(all[4],k),at+" cut timestamp changed: "+k);
        eqFields(s,all[4],fence,at+" cut fence changed");
      }
    }
  }
}
function lifecycle(c,{o}) {
  planOK(c);checkEpochs(c);
  const {e,head}=c,l=e.lifecycle;
  ck(!c.syntheticBindingOmitted,"T026 local-socket sample has no authoritative host events");
  ck(l&&l.kind==="host-usb-device-events"&&nonempty(l.source)&&nonempty(l.sourceRef)&&l.control&&l.run,"missing qualified lifecycle source/control");
  const [old,fresh]=e.epochs, marker=e.events?.[15], j4=e.events?.[16];
  ck(marker?.kind==="midi-tx"&&marker.hex==="9f3213"&&j4?.epoch===1,"no attributed cutoff/reopen boundary");
  for(const [phase,x] of [["positive control",l.control],["run",l.run]]){
    equal(x.source,l.source,phase+" same event source");
    ck(t(x.startUs)&&t(x.endUs)&&x.startUs<x.endUs&&nonempty(x.rawRef),phase+" coverage/raw receipt absent");
    for(const k of ["dropped","truncated","gaps"])equal(x[k],0,phase+" "+k);
    noIssues(x.errors,phase+" observer errors");
    // All candidate-parent/descendant events retained; require exactly two
    // selected usb_device events, and no selected child anomalies.
    ck(Array.isArray(x.events),phase+" events missing");
    for(const ev of x.events)
      ck(t(ev.us)&&ev.us>=x.startUs&&ev.us<=x.endUs&&nonempty(ev.rawRef),phase+" event outside covered raw records");
  }
  const pair=(x,at)=>{
    const d=x.events.filter(v=>v.subsystem==="usb"&&v.devtype==="usb_device"&&v.devpath?.split("/").at(-1)==="3-1");
    equal(d.length,2,at+" target usb_device REMOVE/ADD count");
    const [rem,add]=d;
    equal(rem.action,"remove",at+" first event");equal(add.action,"add",at+" second event");
    ck(rem.us<add.us&&rem.devpath===add.devpath&&nonempty(rem.instance)&&nonempty(add.instance)&&rem.instance!==add.instance,at+" event order/path/instances");
    for(const child of x.events.filter(v=>v!==rem&&v!==add)){
      ck(child.devpath?.includes("/3-1/")||child.devpath?.includes("/3-1:"),at+" unrelated or wrong-parent event");
      const retired=child.action==="remove"||child.action==="unbind";
      const born=child.action==="add"||child.action==="bind";
      ck((retired&&child.instance===rem.instance&&child.us<=add.us)||
         (born&&child.instance===add.instance&&child.us>=rem.us),at+" unexpected child transition");
    }
    return [rem,add];
  };
  const [cr,ca]=pair(l.control,"positive delivery");
  ck(l.control.endUs<=l.run.startUs&&cr.instance!==old.parent.instance,"control is not an independent preceding transition");
  equal(ca.instance,old.parent.instance,"control ADD of initial app");
  eqFields(ca,old.parent,["bus","address"],"control initial app enumeration");
  const [remove,add]=pair(l.run,"reentry");
  equal(add.devpath,ca.devpath,"physical host event path");
  equal(remove.instance,old.parent.instance,"REMOVE old instance");equal(add.instance,fresh.parent.instance,"ADD new instance");
  eqFields(remove,old.parent,["bus","address"],"REMOVE binding");
  eqFields(add,fresh.parent,["bus","address"],"ADD binding");
  ck(l.run.startUs<=e.quietWindows.initial.startUs&&l.run.startUs<=
     Math.min(...Object.values(old.streams).map(f=>f.openUs))&&l.run.endUs>=e.quietWindows.final.endUs,
     "lifecycle coverage omits prerun or final quiet");
  const markerWrite=c.receipt.io[c.receipt.frameLinks[15].segments[0].ioIndex];
  ck(markerWrite.startUs<=remove.us&&add.us-markerWrite.us<=REOPEN&&remove.us<add.us,"unexpected lifecycle timing / ADD deadline");
  for(const h of Object.values(old.streams))ck(h.closeUs>=remove.us,"old handle closed before REMOVE");
  for(const h of Object.values(fresh.streams))ck(h.openUs>=add.us&&h.openUs<=add.us+REOPEN&&h.openUs<=j4.us,"fresh handle not independently reopened after ADD within deadline");
}
function verdict(c,release) {
  const out={provenance:null,transport:null,runtime:null,lifecycle:null};
  const layer=(key,fn)=>{
    try{const detail=fn();out[key]={status:"MATCH"};return detail;}
    catch(e){out[key]={status:"NOT PROVEN",reason:e.message};}
  };
  layer("provenance",()=>provenance(c,release));
  const w=layer("transport",()=>physicalWire(c,release));
  if(w)layer("runtime",()=>runtime(c,release,w));
  else out.runtime={status:"NOT PROVEN",reason:"runtime bytes could not be tied to the exact raw wire dialogue"};
  layer("lifecycle",()=>lifecycle(c,release));
  return {origin:c.e?.origin??"unclassified",...out,
    overall:Object.values(out).every(r=>r.status==="MATCH")
      ?"RECORDED LAYERS MATCH — independent raw/physical review required; no automated native PASS"
      :"FULL SAME-BOOT REENTRY NOT PROVEN"};
}

function example(release) {
  const {m,o}=release;
  // Demonstration descriptor shape, not bytes from a Reentry 2 candidate.
  const descriptorHex="12010002ef020140feca09400102010203010902a7000401008032080b000202020000090400000102020004052400200105240100010424020605240600010705810308001009040100020a00000007050202400000070582024000000904020000010100050924010001090001030904030002010300000724010001410006240201010006240202020009240301030102010009240302040101010009050302400000000005250101010905830240000000000525010103";
  const p={candidate:{build:"SYNTHETIC-ONLY",uf2Sha256:"ab".repeat(32)},profile:{...ID},descriptorHex,
    token:"1234567890ABCDEF",nonces:["ABC123DE","9898ABCD","5729BE08","00007711","ABC00018","FE492099","09820802"]};
  const parent=(instance,address)=>({...ID,bus:3,address,instance,descriptorHex});
  const mkEpoch=(instance,openUs,closeUs)=>{
    // Deliberately reuse device address and node names; logical lifetimes differ.
    const a=parent(instance,57);
    const f=(role,iface,driver,node)=>({id:instance+"-"+role,parentInstance:instance,
      interface:iface,driver,node,openUs,closeUs,sysfs:"/synthetic/usb3/3-1/"+iface+"/"+role});
    return {parent:a,after:{...a},strings:{diagnostics:"Diagnostics",music:"Music"},
      refs:{bindings:"synthetic-bindings",descriptors:"synthetic-descriptors"},
      streams:{midi:f("midi","3-1:1.2","snd-usb-audio","/synthetic/midi"),
        cdc:f("cdc","3-1:1.0","cdc_acm","/synthetic/acm")}};
  };
  const epochs=[mkEpoch("old",700000,1040000),mkEpoch("new",2210000,2800000)];
  const hostRow=(action,us,instance,address)=>({action,us,instance,address,bus:3,
    subsystem:"usb",devtype:"usb_device",devpath:"/synthetic/usb3/3-1",rawRef:"synthetic-event"});
  const source="synthetic event source";
  const coverage=(startUs,endUs,events)=>({source,startUs,endUs,events,dropped:0,truncated:0,gaps:0,errors:[],rawRef:"synthetic raw"});
  const b={candidate:p.candidate,releaseSHA256:RELEASE_SHA,patchSHA256:m.sha256["T023-reset.patch"],
    sdk:m.sdk,tinyusb:m.tinyusb,baseUsbdGitBlob:m.baseUsbdGitBlob,baseUsbdSHA256:m.baseUsbdSHA256,
    derivedUsbdSHA256:m.derivedUsbdSHA256,marker:m.marker,slice1HeaderSHA256:m.slice1HeaderSHA256,markerSite:"DCD_EVENT_BUS_RESET/post-usbd_reset/post-speed",
    markerStrong:true,fakeLinked:false,cdcPersistent:false,osal:"pico",stockUnchanged:true,
    t006RouterSessionUnchanged:true,tokenStorage:"boot-cleared-ram",descriptorHex,
    refs:{build:"synthetic build",branch:"synthetic disassembly",object:"synthetic map",elfUf2:"synthetic image comparison"}};
  const q=(epoch,startUs,endUs)=>({epoch,startUs,endUs,requiredUs:QUIET,state:"complete"});
  const e={origin:"synthetic",epochs,events:[],transportErrors:[],residual:[],
    quietWindows:{initial:q(0,700050,950050),preJ6:q(1,2264100,2514100),final:q(1,2522100,2772100)},
    build:b,load:{candidate:p.candidate,verified:true,separateBoot:true,bootInstance:"old",
      refs:{verifyLoad:"synthetic write verify",separateBoot:"synthetic boot"}},
    lifecycle:{kind:"host-usb-device-events",source,sourceRef:"synthetic source verification",
      control:coverage(200000,500000,[hostRow("remove",250000,"bootrom",56),hostRow("add",300000,"old",57)]),
      run:coverage(610000,2790000,[hostRow("remove",1035000,"old",57),hostRow("add",2200000,"new",57)])}};
  const head={kind:"plan",us:600000,plan:p}, receipt={kind:"receipt",us:2810000,evidence:e,io:[],frameLinks:[]};
  const g=7, subst=x=>x==="g"?g:x==="g+1"?g+1:x;
  const synthSnap=(i)=>{
    const row=o.snapshots[i], words=Object.fromEntries(o.headerLE32.map(k=>[k,0]));
    Object.assign(words,{magic4:MAGIC,challenge:parseInt(p.nonces[i],16),phase:row[1],nrow:row[2],
      musicRX:row[3],wireRouterCalls:row[4],musicTX:row[5],xMask:row[6],staged:row[7],cancelled:row[8],injected:row[9],
      liveG:i<4?7:8,armG:i?7:0,intent:1,rev:1,enable:1});
    if(i)Object.assign(words,{tokenLo:0x90abcdef,tokenHi:0x12345678});
    const stamp=(k,v)=>Object.assign(words,{[k+"Hi"]:1,[k+"Lo"]:v});
    stamp("uptimeUs",i<4?1000000+10000*i:2200000+10000*i);
    if(i>=4){
      stamp("savedUs",1035000);stamp("replayUs",1035000);stamp("offUs",1040000);stamp("onUs",2140000);
      Object.assign(words,{resetQueued:2,resetApplied:2,mounts:1,appliedAtMount:2,
        onOrder:3,lastQueueOrder:6,lastApplyOrder:7,mountOrder:9,admitOrder:10});
    }
    const a=new Uint8Array(HEADER+ROW*words.nrow), v=new DataView(a.buffer);
    o.headerLE32.forEach((k,j)=>v.setUint32(j*4,words[k],true));
    o.rows6LE32.slice(0,words.nrow).flat().forEach((value,j)=>v.setUint32(HEADER+j*4,subst(value),true));
    return asHex(a);
  };
  // Explicit projected wire order: not generated by wireSpec.
  const rq=i=>["cdc-tx",ascii("R "+p.nonces[i]+"\n")], rs=i=>["cdc-rx",synthSnap(i)];
  const wire=[
    rq(0),rs(0),["cdc-tx",ascii("A "+p.token+"\n")],["cdc-rx",ascii("K "+p.token+"\n")],
    rq(1),rs(1),["midi-tx","903c51"],rq(2),rs(2),["midi-tx","903f2b"],["midi-rx","90462b"],
    ["midi-tx","803f11"],["midi-rx","804611"],rq(3),rs(3),["midi-tx","9f3213"],
    rq(4),rs(4),["midi-tx","903c37"],["midi-rx","904337"],["midi-tx","803c21"],["midi-rx","804321"],
    rq(5),rs(5),rq(6),rs(6)
  ];
  for(const [index,[kind,hex]] of wire.entries()){
    const epoch=index<16?0:1, handle=epochs[epoch].streams[kind.split("-")[0]].id;
    const us=index<16?1000000+2000*index:index<24?2250000+2000*(index-16):2520000+2000*(index-24);
    const tx=kind.endsWith("-tx"), op=tx?"write":"read", chunks=[];
    if(!tx&&kind==="cdc-rx"&&hex.length>100){
      chunks.push(hex.slice(0,82));
      for(let j=82;j<hex.length;j+=386)chunks.push(hex.slice(j,j+386));
    }else chunks.push(hex);
    const segments=chunks.map((h,j)=>{
      const startUs=us-10*(chunks.length-j), count=h.length/2, ioIndex=receipt.io.length;
      receipt.io.push({role:kind,handle,epoch,op,startUs,us:startUs+2,
        requested:tx?count:256,count,hex:h,...(tx?{actualHex:h}:{})});
      return {ioIndex,bytes:count};
    });
    e.events.push({kind,epoch,handle,us,hex,transferred:hex.length/2});
    receipt.frameLinks.push({eventIndex:index,segments});
  }
  return loadCapture(JSON.stringify(head)+"\n"+JSON.stringify(receipt)+"\n");
}
function selfTest(release,report) {
  equal(shaText("abc"),"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","SHA-256 known vector");
  const base=example(release);
  const cpy=()=>loadCapture(JSON.stringify(base.head)+"\n"+JSON.stringify(base.receipt));
  const layers=["provenance","transport","runtime","lifecycle"];
  const run=(c,expect,name,detail)=>{
    const result=verdict(c,release);
    for(const k of layers)equal(result[k].status,expect.includes(k)?"NOT PROVEN":"MATCH",name+" "+k+" "+JSON.stringify(result[k]));
    if(detail)ck(expect.some(k=>result[k].reason?.includes(detail)),name+": failed for unexpected reason "+JSON.stringify(result));
    report((expect.length?"REJECT ":"MATCH ")+name+(expect.length?" — "+expect.map(k=>k+": "+result[k].reason).join("; "):""));
  };
  run(base,[],"synthetic complete record (g=7, fragmented reads, reused devnum, distinct logical handles)");
  const gap=cpy();gap.e.lifecycle=null;
  run(gap,["lifecycle"],"synthetic traffic/runtime with explicit host evidence gap","missing qualified lifecycle");
  function setFrame(c,i,h){
    const row=c.e.events[i], link=c.receipt.frameLinks[i], old=row.hex;
    ck(hex(h),"invalid test mutation");
    let at=0;
    for(const [j,l] of link.segments.entries()){
      const s=c.receipt.io[l.ioIndex], block=j===link.segments.length-1?h.slice(at):h.slice(at,at+2*l.bytes);
      l.bytes=block.length/2;s.count=l.bytes;s.hex=block;
      if(s.op==="write"){s.requested=s.count;s.actualHex=block;}
      at+=block.length;
    }
    row.hex=h;row.transferred=h.length/2;
    ck(old!==h,"ineffective mutation");
  }
  function word(c,i,k,n){
    const a=fromHex(c.e.events[i].hex), v=new DataView(a.buffer);
    const offs=typeof k==="number"?HEADER+4*k:4*release.o.headerLE32.indexOf(k);
    v.setUint32(offs,n,true);setFrame(c,i,asHex(a));
  }
  let negatives=0;
  const bad=(name,expect,mutate,why)=>{
    const c=cpy();mutate(c);run(c,expect,name,why);negatives++;
  };
  const wr=["transport","runtime"], pr=["provenance"], rt=["runtime"], lc=["lifecycle"];
  const bind=["transport","runtime","lifecycle"];
  bad("wrong ARM ACK token",wr,c=>setFrame(c,3,ascii("K 1234567890ABCDEE\n")),"frozen wire");
  bad("crossed CDC challenge",wr,c=>word(c,17,"challenge",parseInt(c.p.nonces[3],16)),"crossed/stale");
  bad("reused planned challenge",layers,c=>{c.p.nonces[6]=c.p.nonces[5];},"distinct");
  bad("short CDC body",wr,c=>setFrame(c,25,c.e.events[25].hex.slice(0,-2)),"frame byte length");
  bad("wrong transformed host key",wr,c=>setFrame(c,19,"904237"),"frozen wire");
  bad("extra host frame",wr,c=>c.e.events.push(c.e.events[25]),"wire record count");
  bad("short host write",wr,c=>{c.receipt.io[c.receipt.frameLinks[2].segments[0].ioIndex].requested++;},"short write");
  bad("unlinked new host bytes",wr,c=>{
    const row=c.receipt.io.at(-1), startUs=row.us+1;
    c.receipt.io.push({...row,startUs,us:startUs+1,hex:"fe",count:1});
  },"trailing raw I/O");
  bad("short final quiet",wr,c=>{c.e.quietWindows.final.endUs=c.e.quietWindows.final.startUs+QUIET-1;},"quiet window");
  bad("wrong app product",bind,c=>{c.e.epochs[1].parent.product="incumbent";},"profile.product");
  bad("old file renewed under a reused handle ID",bind,c=>{c.e.epochs[1].streams.midi.id=c.e.epochs[0].streams.midi.id;},"reused/missing handle");
  bad("same g after parent change",rt,c=>word(c,17,"liveG",7),"liveG");
  bad("wrong high 32 bits of retained ARM token",rt,c=>word(c,17,"tokenHi",0x12345679),"full boot RAM token");
  bad("runtime clock restarted",rt,c=>word(c,17,"uptimeUsHi",0),"regressed");
  bad("premature B release",rt,c=>word(c,17,"xMask",0),"xMask");
  bad("B terminal Off rewritten as On",rt,c=>word(c,25,22*6+5,0x914113),"row 23");
  bad("A release changed to current route key",rt,c=>word(c,17,13*6+5,0x804300),"row 14");
  bad("detached RX before TX",rt,c=>word(c,17,11*6+1,1),"row 12");
  bad("marker routed as a real Router ingress",rt,c=>word(c,17,"wireRouterCalls",4),"wireRouterCalls");
  bad("staged marker never cancelled",rt,c=>word(c,17,"cancelled",0),"cancelled");
  bad("stale replay re-stamped g+1",rt,c=>word(c,17,16*6+2,8),"row 17");
  bad("stale probe returned success not stale",rt,c=>word(c,17,16*6+4,0),"row 17");
  bad("stale probe did reach sink",rt,c=>word(c,17,"staleSinkCalls",1),"staleSinkCalls");
  bad("replay timestamp differs",rt,c=>word(c,17,"replayUsLo",1035001),"timestamp");
  bad("only queued reset",rt,c=>word(c,17,"resetApplied",0),"queued/applied");
  bad("mount before processed reset",rt,c=>word(c,17,"mountOrder",5),"ordinal fence");
  bad("terminal READ exposes sticky fault",rt,c=>word(c,25,"fault",1),"fault");
  bad("coherent but extra application row",rt,c=>{
    const a=fromHex(c.e.events[25].hex), b=new Uint8Array(a.length+ROW);b.set(a);
    new DataView(b.buffer).setUint32(4*release.o.headerLE32.indexOf("nrow"),24,true);
    setFrame(c,25,asHex(b));
  },"nrow");
  bad("native build used fake marker object",pr,c=>{c.e.build.fakeLinked=true;},"fake exclusion");
  bad("native reset marker in wrong branch",pr,c=>{c.e.build.markerSite="IRQ";},"marker location");
  bad("no separately verified load",pr,c=>{c.e.load.verified=false;},"verified load");
  bad("control ADD for wrong incarnation",lc,c=>{c.e.lifecycle.control.events[1].instance="prior";},"control ADD");
  bad("missing actual ADD with matching snapshots",lc,c=>c.e.lifecycle.run.events.pop(),"REMOVE/ADD count");
  bad("child-only bind/unbind",lc,c=>{for(const r of c.e.lifecycle.run.events)r.devtype="usb_interface";},"REMOVE/ADD count");
  bad("unexplained kernel sequence gap",lc,c=>{c.e.lifecycle.run.gaps=1;},"run gaps");
  bad("host overflow",lc,c=>{c.e.lifecycle.run.dropped=1;},"run dropped");
  bad("capture truncated during positive control",lc,c=>{c.e.lifecycle.control.truncated=1;},"positive control truncated");
  bad("fresh opens precede real ADD",lc,c=>{c.e.lifecycle.run.events[1].us=2220000;},"after ADD");
  bad("coverage stops before final quiet",lc,c=>{c.e.lifecycle.run.endUs=2550000;},"coverage");
  report("Self-test complete: 1 synthetic all-layer match, 1 intentional lifecycle-gap positive, "+negatives+" intended negative receipts; no hardware I/O.");
}

function fromT026(raw,sha,sidecar={}) {
  const arr=raw.trim().split("\n").map(JSON.parse);
  ck(arr.length===2&&arr[0]?.kind==="plan"&&arr[1]?.kind==="receipt","T026 original plan + receipt required");
  const [a,z]=arr, p=a.plan, attrs=p.bounds;
  const syn=a.offlineOnly===true&&z.offlineOnly===true;
  ck(syn||(a.offlineOnly===undefined&&z.offlineOnly===undefined),"inconsistent T026 synthetic markers");
  eqFields(p,{releaseSHA256:RELEASE_SHA,oracleSHA256:ORACLE_SHA},["releaseSHA256","oracleSHA256"],"T026 frozen inputs");
  eqFields(attrs,{responseUs:WAIT,quietUs:QUIET,addUs:REOPEN,nodesUs:REOPEN},["responseUs","quietUs","addUs","nodesUs"],"T026 precommitted bounds");
  ck(Array.isArray(z.errors)&&Array.isArray(z.residual),"T026 acquisition errors/residual not preserved");
  ck(t(z.startUs)&&t(z.endUs)&&z.startUs<=z.endUs&&(syn||(t(a.us)&&a.us<=z.startUs)),"T026 raw plan/capture clock missing");
  const h={kind:"plan",us:syn?z.startUs:a.us,plan:{candidate:p.candidate,profile:p.profile,token:p.K,nonces:p.tags}};
  const r={kind:"receipt",us:z.endUs,io:[],frameLinks:[],cut:z.cut};
  const e=r.evidence={origin:syn?"T026 local-socket synthetic (no native descriptor/host evidence)":"T026 native receipt (requires raw review)",
    epochs:[],events:[],quietWindows:{},transportErrors:[...z.errors],residual:z.residual,build:sidecar.build,load:sidecar.load,lifecycle:null};
  if(z.completeTrafficLocal!==true)e.transportErrors.push("T026 local dialogue incomplete");
  function local(s,u,at){
    ck(s?.state==="present"&&t(s.inode)&&nonempty(s.devPath),at+" missing local parent instance");
    for(const [a,b] of [["idVendor","vid"],["idProduct","pid"],["serial","serial"],["product","product"],
        ["bConfigurationValue","config"],["busnum","bus"],["devnum","address"]])
      equal(s[a],String(u[b]),at+" local "+a);
    if(!syn)ck(s.devPath.endsWith("/3-1"),at+" local path");
    return s.devPath+"#"+s.inode;
  }
  function strValue(x,i,s){
    if(syn){equal(x,s,"synthetic interface label "+i);return x;}
    equal(x?.value,s,"live interface string "+i);
    ck(x?.path?.endsWith("/3-1/3-1:1."+i+"/interface"),"wrong live interface string parent");
    const text=Array.from(fromHex(x.actualHex),c=>String.fromCharCode(c)).join("");
    ck(text===s||text===s+"\n","wrong raw interface string bytes");
    return x.value;
  }
  const piv=z.probeBefore;
  if(!syn){
    eqFields(piv,{path:"3-2",busnum:"3",idVendor:"2e8a",idProduct:"000c",serial:"5044466888A8CC1C",
               product:"Debugprobe on Pico (CMSIS-DAP)"},
             ["path","busnum","idVendor","idProduct","serial","product"],"probe identity");
    ck(same(piv,z.probeAfter),"Zero probe before/after mismatch");
  }
  ck(Array.isArray(z.epochs)&&z.epochs.length===2,"T026 needs two observed epochs");
  const aBefore=z.epochs[0].before;
  eqFields(aBefore.usb,p.generation,[...Object.keys(ID),"bus","address"],"initial precommitted parent");
  h.plan.descriptorHex=aBefore.descriptorHex;
  if(!syn){
    ck(digest(p.candidate?.descriptorSHA256),"missing independent descriptor digest");
    equal(sha(fromHex(h.plan.descriptorHex)),p.candidate.descriptorSHA256,"live descriptor vs independent manifest");
  }
  const usedIds=new Set();
  for(const [i,x] of z.epochs.entries()){
    equal(x.epoch,i+1,"T026 epoch index");
    ck(x.before&&x.after&&same(x.before,x.after),"T026 epoch lacks matching observed active snapshots");
    const y={refs:{bindings:"capture.jsonl#epochs["+i+"]",descriptors:"capture.jsonl#epochs["+i+"].before"},
      strings:{},streams:{}};
    eqFields(x.before.usb,x.generation,[...Object.keys(ID),"bus","address"],"epoch observed generation");
    for(const [a,b] of [["before","parent"],["after","after"]]){
      const raw=x[a], instance=local(raw.localParent,raw.usb,"epoch "+i+" "+a);
      equal(raw.descriptorHex,h.plan.descriptorHex,"same manifest-linked descriptors");
      const diagnostics=strValue(raw.strings["0"],0,"Diagnostics"),music=strValue(raw.strings["2"],2,"Music");
      y[b]={...raw.usb,instance,descriptorHex:raw.descriptorHex};y.strings={diagnostics,music};
    }
    ck(x.openAttempts?.length===2,"record both logical opens; no successful retry");
    for(const k of ["midi","cdc"]){
      const o=x.handles[k], b=x.before.bindings[k], attempt=x.openAttempts.find(v=>v.role===k);
      ck(o&&t(o.openId)&&!usedIds.has(o.openId)&&t(o.fd)&&!o.closeError,"wrong logical handle or close error");
      usedIds.add(o.openId);
      ck(attempt&&!attempt.error&&attempt.openId===o.openId&&attempt.fd===o.fd&&attempt.endUs===o.openUs&&
        attempt.node===o.node&&o.closeStartUs<=o.closeUs&&o.closeStartUs>=o.openUs,"missing raw open/close attribution");
      equal(o.node,b.node,"opened character device");
      equal(o.sysfsAncestor,b.ancestor,"opened sysfs ancestor");
      if(!syn)ck(Array.isArray(b.mm)&&b.mm.length===2&&b.mm[0]===o.rdevMajor&&b.mm[1]===o.rdevMinor&&
        t(o.nodeDev)&&t(o.nodeInode)&&o.nodeInode>0,"fstat character device/ancestry mismatch");
      y.streams[k]={id:String(o.openId),parentInstance:y.parent.instance,interface:b.iface,driver:b.driver,node:o.node,sysfs:o.sysfsAncestor,
        openUs:o.openUs,closeUs:o.closeUs};
    }
    e.epochs.push(y);
  }
  for(const q of z.quietWindows){
    const map={initial:"initial","J5-to-J6":"preJ6",tail:"final"}, id=map[q.stage];
    ck(id&&!e.quietWindows[id],"unexpected/duplicate T026 quiet window");
    e.quietWindows[id]={...q,epoch:q.epoch-1};
  }
  r.io=z.io.map(x=>{
    const f=z.epochs[x.epoch-1]?.handles?.[x.role];
    ck(f&&x.openId===f.openId&&x.fd===f.fd,"raw T026 FD/open ID not in epoch");
    const dir=x.op==="write"?"tx":"rx";
    return {...x,stage:x.stage,startUs:x.op==="cut-old-poll"?x.us:x.startUs,handle:String(x.openId),epoch:x.epoch-1,role:x.role+"-"+dir};
  });
  const w=z.frames;
  for(const [i,f] of w.entries()){
    ck(["TX","RX"].includes(f.direction),"T026 frame direction");
    const f0={kind:f.role+"-"+f.direction.toLowerCase(),epoch:f.epoch-1,handle:String(f.openId),
      us:f.us,hex:f.hex,transferred:f.transferred};
    e.events.push(f0);r.frameLinks.push({eventIndex:i,segments:f.segments});
  }
  const x=z.cut, oldClose=Math.max(...Object.values(z.epochs[0].handles).map(f=>f.closeUs));
  ck(x&&x.markerFrame===15&&w[15]?.hex==="9f3213"&&x.markerUs===w[15].us&&x.oldClosedUs===oldClose,
     "T026 cut not tied to observed marker/old closes");
  ck(Array.isArray(x.localSamples)&&x.localSamples.length>1&&t(x.freshSeenUs)&&t(x.readyForFreshOpensUs)&&
     x.freshSeenUs>=oldClose&&x.freshSeenUs-x.markerUs<=REOPEN&&
     x.readyForFreshOpensUs>=x.freshSeenUs&&x.readyForFreshOpensUs-x.freshSeenUs<=REOPEN,"T026 local sampled cut/reopen timing");
  const quietOld=x.localSamples.find(y=>y.state==="absent");
  const last=x.localSamples.at(-1), newParent=e.epochs[1].parent;
  ck(quietOld&&t(quietOld.us)&&x.markerUs<=quietOld.us&&quietOld.us<=oldClose&&
     t(last.us)&&quietOld.us<last.us&&last.us<=x.freshSeenUs,"missing measured absent/fresh local observations");
  equal(local(last,newParent,"sampled fresh"),newParent.instance,"fresh sampled instance");
  equal(local(x.freshParent,newParent,"fresh parent at open"),newParent.instance,"new epoch instance");
  for(const fd of Object.values(z.epochs[1].handles))
    ck(fd.startUs>=x.readyForFreshOpensUs&&fd.openUs-x.freshSeenUs<=REOPEN,"fresh file open not in local observation window");
  // Forward independently reviewed lifecycle only, never promote local samples.
  if(sidecar.lifecycle&&!syn&&z.lifecycle?.qualification==="external: needs independent review"&&
      Array.isArray(z.lifecycle.errors)&&z.lifecycle.errors.length===0&&
      ["loadLifecycleControl","hostEvents","hostCoverage"].every(k=>nonempty(z.lifecycle.authoritativeRefs?.[k])&&
         z.lifecycle.authoritativeRefs[k]===p.refs?.[k]&&z.lifecycle.authoritativeRefs[k]===sidecar.lifecycle.originalRefs?.[k])){
    e.lifecycle=sidecar.lifecycle;
  }
  e.lifecycleCollectorStatus=z.lifecycle;
  return {head:h,receipt:r,p:h.plan,e,syntheticBindingOmitted:syn};
}

function cli(args,read,sha,write) {
  const [cmd,manifest,oracle,path,sidecar]=args;
  ck((args.length===3&&["self-test","example"].includes(cmd))||(args.length===4&&cmd==="verify")||([4,5].includes(args.length)&&cmd==="verify-t026"),
    "usage: node T027-checker.cjs {self-test|example} RELEASE.json ORACLE.json | verify RELEASE.json ORACLE.json CAPTURE.jsonl | verify-t026 RELEASE.json ORACLE.json ORIGINAL.jsonl [REVIEWED.json]");
  const release=inputs(read(manifest),read(oracle),sha);
  if(cmd==="self-test"){selfTest(release,write);return 0;}
  if(cmd==="example"){
    const c=example(release);write(JSON.stringify(c.head)+"\n"+JSON.stringify(c.receipt));return 0;
  }
  const c=cmd==="verify-t026"?fromT026(read(path),sha,sidecar?JSON.parse(read(sidecar)):{}):loadCapture(read(path));
  const out=verdict(c,release);
  write(JSON.stringify(out,null,2));
  return ["provenance","transport","runtime","lifecycle"].every(k=>out[k].status==="MATCH")?0:1;
}
if(typeof require==="function"&&typeof module==="object"&&require.main===module){
  try{
    const fs=require("node:fs"), c=require("node:crypto");
    process.exitCode=cli(process.argv.slice(2),p=>fs.readFileSync(p,"utf8"),
      s=>c.createHash("sha256").update(s).digest("hex"),console.log);
  }catch(e){console.error("NOT PROVEN — "+e.message);process.exitCode=1;}
}
