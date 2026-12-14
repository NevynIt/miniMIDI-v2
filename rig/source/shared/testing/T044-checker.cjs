// O001/T044: host-only T042 version, derived from frozen Testing T027 (a302f967…93c5). No device I/O.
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
  const want=expandedWire(o,p,c.ready), frames=e.events;
  const markerIndex=semanticMarker(want);
  noIssues(e.transportErrors,"transport errors");
  noIssues(e.residual,"unsolicited/partial/trailing data");
  equal(frames.length,want.length,"wire record count");
  ck(Array.isArray(r.io)&&Array.isArray(r.frameLinks)&&r.frameLinks.length===frames.length,"missing raw syscall links");
  let previous=head.us;
  for(const s of r.io){
    ck(t(s.startUs)&&t(s.us)&&s.startUs>=previous&&s.us>=s.startUs&&s.us<=r.us,"raw syscall order");
    ck(s.op==="poll" ? t(s.timeoutMs)&&Array.isArray(s.ready) :
       s.op==="cut-old-poll" ? t(s.flags) : (s.op==="read"||s.op==="write")&&t(s.requested)&&s.requested>0,"invalid raw operation");
    previous=s.us;
  }
  const consumed=new Set(), snapshots=[];
  const onlyEagain=s=>s.op==="read"&&s.count===null&&s.errno===11&&!s.hex&&!s.actualHex;
  const aux = (s,i) => {
    if(s.op==="poll")return c.ready.pollIndices.includes(i);
    if(onlyEagain(s))return true;
    const cut=r.cut, m=frames[markerIndex];
    if(!cut||s.epoch!==0||s.startUs<m.us||s.us>cut.oldClosedUs||
       !["marker-wait-old","marker-to-old-close"].includes(s.stage))return false;
    // Negative readiness and EOF corroborate local closure only; never events.
    if(s.op==="cut-old-poll")return (s.flags&24)!==0&&(s.flags&32)===0&&!s.hex&&!s.actualHex;
    if(s.op!=="read"||s.hex||s.actualHex)return false;
    if(s.count===0&&s.errno===undefined)return true;
    return s.stage==="marker-to-old-close"&&s.count===null&&[5,19,108].includes(s.errno)&&
      nonempty(cut.expectedOldCloseError)&&s.error===cut.expectedOldCloseError;
  };
  const validateRawHandle=(s)=>{
    ck(s.epoch===0||s.epoch===1,"unknown raw I/O epoch");
    ck(/^(midi|cdc)-(tx|rx)$/.test(s.role),"unknown raw role");
    equal(["poll","cut-old-poll"].includes(s.op)?"read":s.op,s.role.endsWith("-tx")?"write":"read","syscall direction");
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
      for(let k=linkIndex+1;k<seg.ioIndex;k++)ck(aux(r.io[k],k),where+" orphaned raw I/O index "+k);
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
      equal(s.challenge,parseInt(z.tag??p.nonces[z.read],16),"J"+z.read+" crossed/stale challenge");
      snapshots[z.read]=s;
    }
    if(!tx)ck(i>0&&frames[i-1].kind.endsWith("-tx")&&x.us-frames[i-1].us<=c.responseUs,where+" reply deadline");
  }
  for(let k=linkIndex+1;k<r.io.length;k++)ck(aux(r.io[k],k),"unconsumed trailing raw I/O "+k);
  const marker=frames[markerIndex], j4=frames[want.findIndex(z=>z.read===4)-1], j5=frames[want.findIndex(z=>z.read===5)],
    j6tx=frames[want.findIndex(z=>z.read===6)-1], j6=frames[want.findIndex(z=>z.read===6)];
  const windows=[
    ["initial",0,Math.max(...Object.values(e.epochs[0].streams).map(f=>f.openUs)),frames[0].us],
    ["preJ6",1,j5.us,j6tx.us],
    ["final",1,j6.us,Math.min(...Object.values(e.epochs[1].streams).map(f=>f.closeUs))]
  ];
  for(const [id,ep,lo,hi] of windows){
    const q=e.quietWindows?.[id];
    ck(q&&q.epoch===ep&&q.state==="complete"&&q.requiredUs===c.quietUs&&t(q.startUs)&&t(q.endUs)&&
       lo<=q.startUs&&q.endUs<=hi&&q.endUs-q.startUs>=c.quietUs,"missing/short/misattributed "+id+" quiet window");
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
  const w=expandedWire(o,c.p,c.ready), ix=semanticMarker(w);
  const [old,fresh]=e.epochs, marker=e.events?.[ix], j4=e.events?.[w.findIndex(z=>z.read===4)-1];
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
  const markerWrite=c.receipt.io[c.receipt.frameLinks[ix].segments[0].ioIndex];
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

function fromT043(raw,sha,sidecar,ready,o) {
  const arr=raw.trim().split("\n").map(JSON.parse);
  ck(arr.length===2&&arr[0]?.kind==="plan"&&arr[1]?.kind==="receipt","T026 original plan + receipt required");
  const [a,z]=arr, p=a.plan, attrs=p.bounds;
  const syn=a.offlineOnly===true&&z.offlineOnly===true;
  ck(syn||(a.offlineOnly===undefined&&z.offlineOnly===undefined),"inconsistent T026 synthetic markers");
  eqFields(p,{releaseSHA256:RELEASE_SHA,oracleSHA256:ORACLE_SHA},["releaseSHA256","oracleSHA256"],"T026 frozen inputs");
  eqFields(attrs,{addUs:REOPEN,nodesUs:REOPEN},["addUs","nodesUs"],"T026 precommitted bounds");
  for(const [k,v] of [["responseUs",WAIT],["quietUs",QUIET]]){
    if(syn)ck(t(attrs[k])&&attrs[k]>0&&attrs[k]<=v,"invalid scaled socket-model "+k);
    else equal(attrs[k],v,"unchanged native "+k);
  }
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
  const cutAt=semanticMarker(expandedWire(o,h.plan,ready));
  ck(x&&x.markerFrame===cutAt&&w[cutAt]?.hex==="9f3213"&&x.markerUs===w[cutAt].us&&x.oldClosedUs===oldClose,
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
  return {head:h,receipt:r,p:h.plan,e,syntheticBindingOmitted:syn,ready,quietUs:attrs.quietUs,responseUs:attrs.responseUs};
}


const AMENDMENT="f146d71e7864fad09d0c2d35b23f704313651015bc513c88ee1f743fe6614f04";
const AMEND_ORACLE="92f28eec3146117bf6b3bc668eab7d3943cf955cc6a3653fd7b1e9fd96dcd46c";
const AMEND_ID="O001-T042-J2-v1";
function pinned042(rText,oText,aText,jText,sha=shaText){
  const base=inputs(rText,oText,sha);
  equal(sha(aText),AMENDMENT,"frozen T042 release SHA");
  equal(sha(jText),AMEND_ORACLE,"frozen T042 host amendment SHA");
  const a=JSON.parse(aText),j=JSON.parse(jText);
  equal(a.release,AMEND_ID,"T042 release id");equal(a.sha256["T042-J2-v1.json"],AMEND_ORACLE,"T042 pins");
  equal(j.id,AMEND_ID,"T042 amendment id");equal(j.baseRelease,RELEASE_SHA,"unchanged T023 release");
  equal(j.baseOracle,ORACLE_SHA,"unchanged T023 oracle");
  equal(j.maxAttempts,5,"read cap");equal(j.minimumGapAfterBOnlyUs,25000,"WAIT minimum");
  equal(j.aggregateDeadlineFromA1WriteReturnUs,2000000,"readiness deadline");
  equal(j.additionalPlannedTags,4,"precommitted extra tags");equal(j.oneA1WriteHex,"903c51","sole A1 write");
  return {...base, amendment:j};
}
const u64=(s,k)=>(BigInt(s[k+"Hi"])<<32n)|BigInt(s[k+"Lo"]);
const wordHex=(h,i,v)=>h.slice(0,8*i)+asHex([v&255,(v>>>8)&255,(v>>>16)&255,v>>>24])+h.slice(8*i+8);
function framePrefix(s,o,i,g,token){
  const at="pristine anchor J"+i, x=o.snapshots[i], num=v=>v==="g"?g:v;
  for(const [j,key] of o.snapshotColumns.entries())if(j>0)
    equal(s[({rx:"musicRX",tx:"musicTX"})[key]??key],num(x[j]),at+" "+key);
  for(const k of ["intent","rev","enable"])equal(s[k],1,at+" Session "+k);
  for(const k of ["fault","slotFull","staleSinkCalls","cdcDiscardBytes","resetQueued","resetApplied","mounts",
    "appliedAtMount","onOrder","lastQueueOrder","lastApplyOrder","mountOrder","admitOrder"])equal(s[k],0,at+" "+k);
  for(const k of ["savedUs","replayUs","offUs","onUs"])ck(u64(s,k)===0n,at+" "+k);
  equal(s.armG,i===0?0:g,at+" arm generation");
  ck(u64(s,"token")===(i===0?0n:token),at+" full boot token");
  ck(u64(s,"uptimeUs")>0n,at+" uptime zero");
  for(const [i,row] of s.rows.entries())ck(allMatch(row,o.rows6LE32[i].map(num)),at+" wrong exact old row "+(i+1));
}
function rawReadiness(raw,{o,amendment:j},sha=shaText){
  const lines=raw.trim().split("\n").map(JSON.parse);
  ck(lines.length===2&&lines[0]?.kind==="plan"&&lines[1]?.kind==="receipt","T043 original flushed plan + receipt required");
  const [a,z]=lines,p=a.plan, w=z.frames, io=z.io, d=z.j2Ready;
  const syn=a.offlineOnly===true&&z.offlineOnly===true;
  ck(syn||(a.offlineOnly===undefined&&z.offlineOnly===undefined),"inconsistent synthetic markers");
  const response=p.bounds?.responseUs;
  if(syn)ck(t(response)&&response>0&&response<=WAIT,"invalid scaled socket-model response bound");
  else equal(response,WAIT,"unchanged native response bound");
  eqFields(p,{releaseSHA256:RELEASE_SHA,oracleSHA256:ORACLE_SHA},["releaseSHA256","oracleSHA256"],"T043 unchanged base inputs");
  const x=p.j2Ready;
  equal(x?.id,AMEND_ID,"planned amendment");
  equal(x.releaseSHA256??p.amendmentReleaseSHA256,AMENDMENT,"pre-send T042 release pin");
  if(x.amendmentSHA256!==undefined&&x.oracleSHA256!==undefined)
    equal(x.amendmentSHA256,x.oracleSHA256,"conflicting pre-send T042 machine pins");
  equal(x.amendmentSHA256??x.oracleSHA256??p.amendmentOracleSHA256,AMEND_ORACLE,"pre-send T042 machine oracle pin");
  ck(Array.isArray(p.tags)&&p.tags.length===7&&Array.isArray(x.extraTags)&&x.extraTags.length===j.additionalPlannedTags,
    "need seven base tags and four extra preplanned tags");
  const all=[...p.tags,...x.extraTags], tries=[p.tags[2],...x.extraTags];
  ck(all.every(v=>upper(v,8))&&new Set(all).size===all.length,"11 distinct precommitted canonical tags required");
  ck(upper(p.K,16)&&p.K!=="0000000000000000","precommitted nonzero ARM token");
  eqFields(p.profile,ID,Object.keys(ID),"independently planned YD identity");
  if(!syn)equal(p.candidate?.uf2Sha256,j.candidateUf2,"released exact UF2 pin");
  ck(Array.isArray(w)&&Array.isArray(io)&&Array.isArray(z.errors)&&Array.isArray(z.residual),"raw frame, error or syscall evidence absent");
  ck(t(z.startUs)&&t(z.endUs)&&z.startUs<=z.endUs&&(syn||(t(a.us)&&a.us<=z.startUs)),"monotonic raw pre-send/capture timestamps missing");
  const ep=z.epochs?.[0], old=ep?.before;
  ck(ep?.epoch===1&&old?.localParent?.state==="present"&&nonempty(old.localParent.devPath)&&t(old.localParent.inode),"old bound incarnation missing");
  eqFields(old.usb,p.generation,[...Object.keys(ID),"bus","address"],"old parent observed");
  eqFields(p.generation,p.profile,Object.keys(ID),"independent profile");
  if(!syn){
    validateDescriptor(old.descriptorHex);equal(sha(fromHex(old.descriptorHex)),p.candidate?.descriptorSHA256,"old descriptor digest from independent plan");
    for(const [i,name] of [["0","Diagnostics"],["2","Music"]]){
      const q=old.strings?.[i];
      equal(q?.value,name,"raw live "+name);ck(q.path?.endsWith("/3-1/3-1:1."+i+"/interface"),"wrong old interface parent");
      ck(q.actualHex===ascii(name+"\n")||q.actualHex===ascii(name),"wrong old interface bytes");
    }
  }else equal(old.descriptorHex,"synthetic","explicit local-socket descriptor sentinel");
  const ids=new Set();
  for(const [k,iface,driver] of [["midi","3-1:1.2","snd-usb-audio"],["cdc","3-1:1.0","cdc_acm"]]){
    const f=ep.handles?.[k], b=old.bindings?.[k], op=ep.openAttempts?.find(o=>o.role===k);
    ck(f&&b&&op&&!op.error&&!f.closeError&&t(f.openId)&&!ids.has(f.openId)&&t(f.fd)&&f.openId===op.openId&&f.fd===op.fd&&
      f.openUs===op.endUs&&f.node===op.node&&f.node===b.node&&f.sysfsAncestor===b.ancestor&&t(f.closeUs)&&f.closeUs>f.openUs,
      "old "+k+" actual open/close binding");
    ids.add(f.openId);
    if(!syn)ck(b.iface===iface&&b.driver===driver&&b.ancestor.includes("/3-1/"+iface+"/")&&
      b.mm?.[0]===f.rdevMajor&&b.mm?.[1]===f.rdevMinor,"old "+k+" sysfs/fstat attribution");
  }
  ck(ep.handles.cdc.node!==ep.handles.midi.node,"CDC is not a separate endpoint");
  if(!syn){
    eqFields(z.probeBefore,{path:"3-2",busnum:"3",idVendor:"2e8a",idProduct:"000c",serial:"5044466888A8CC1C"},
      ["path","busnum","idVendor","idProduct","serial"],"independent Zero probe");
    ck(same(z.probeBefore,z.probeAfter),"Zero probe changed");
  }
  let used=-1, last=z.startUs, lastFrame=z.startUs, faultFrame=0, t0=null, deadline=null, winner=null, nextFrameIndex=null;
  const results=[], pollIndices=[];
  function gap(k,stage,receive=false,boundary=false){
    const row=io[k];
    ck(row?.epoch===1&&t(row.startUs)&&t(row.us)&&row.startUs>=last&&row.us>=row.startUs,
      "unlinked raw data or operation at io["+k+"]");
    const h=ep.handles[row.role];
    ck(h&&row.fd===h.fd&&row.openId===h.openId&&row.startUs>=h.openUs&&row.us<=h.closeUs,
      "unattributed interstitial old-handle I/O at io["+k+"]");
    if(row.op==="poll"){
      ck(/^J2#[1-5]$/.test(stage)&&row.role==="cdc"&&row.startUs>=t0&&row.us<=deadline&&
        t(row.timeoutMs)&&row.timeoutMs<=20&&Array.isArray(row.ready)&&!row.error&&!row.privacyGap&&
        row.errno===undefined&&!row.hex&&!row.actualHex,
        "bad readiness poll metadata at io["+k+"]");
      if(boundary)equal(row.stage,stage+"-ready-boundary","post-READY quiet boundary poll");
      else if(receive)equal(row.stage,stage,"raw response poll");
      else ck([stage+"-spacing",stage+"-before-write"].includes(row.stage),"unexpected pre-request poll stage");
      if(row.ready.length!==0){
        ck(receive&&!boundary&&row.ready.length===1&&allMatch(row.ready[0],["cdc",1]),"unexpected ready/error fd while polling "+stage);
        const data=io[k+1];
        ck(data?.op==="read"&&data.role==="cdc"&&data.openId===h.openId&&data.stage===stage,
           "POLLIN not followed by captured raw CDC read at io["+k+"]");
      }
      pollIndices.push(k);
    }else{
      ck(row.op==="read"&&row.errno===11&&row.count===null&&!row.hex&&!row.actualHex,
        "unlinked raw data or operation at io["+k+"]");
    }
    last=row.us;
  }
  function link(i,role,dir,stage){
    faultFrame=i;
    const frame=w[i];ck(frame,"missing or incomplete frame "+i+" "+stage);
    eqFields(frame,{epoch:1,role,direction:dir,stage},["epoch","role","direction","stage"],"frame "+i+" "+stage);
    const h=ep.handles[role], tx=dir==="TX";
    equal(frame.openId,h.openId,"frame "+i+" bound open ID");
    ck(t(frame.us)&&frame.us>=lastFrame&&frame.us<=h.closeUs,"frame "+i+" host ordering");
    ck(Array.isArray(frame.segments)&&frame.segments.length>0&&(!tx||frame.segments.length===1),"frame "+i+" lacks raw segments / split write");
    let start=null,end=null,body="";
    for(const v of frame.segments){
      const o=io[v.ioIndex];
      ck(t(v.ioIndex)&&v.ioIndex>used&&o,"raw raw index reused/missing at frame "+i);
      for(let missed=used+1;missed<v.ioIndex;missed++)gap(missed,stage,!tx);
      used=v.ioIndex;
      eqFields(o,{epoch:1,role,openId:h.openId,fd:h.fd,op:tx?"write":"read",stage},
        ["epoch","role","openId","fd","op","stage"],"raw "+stage);
      ck(t(o.startUs)&&t(o.us)&&o.startUs>=last&&o.startUs>=h.openUs&&o.us>=o.startUs&&o.us<=frame.us,
        "raw syscall time order for "+stage);
      ck(!o.error&&o.errno===undefined&&t(o.count)&&o.count>0&&t(o.requested)&&o.count<=o.requested,
        "failed/ambiguous raw "+stage);
      equal(v.offset??0,0,"raw byte offset");equal(v.bytes,o.count,"raw byte coverage");
      const b=tx?o.actualHex:o.hex;
      ck(hex(b)&&b.length===o.count*2,"raw actual count for "+stage);
      if(tx){equal(o.count,o.requested,"short write, no safe continuation");bytesEq(o.hex,b,"actual host write vs requested");}
      start??=o.startUs;end=o.us;last=end;body+=b;
    }
    ck(start>=lastFrame,"frame "+i+" operation ordering");
    bytesEq(frame.hex,body,"frame "+i+" versus original syscalls");equal(frame.transferred,body.length/2,"raw-linked count");
    lastFrame=frame.us;
    return {start,end,body};
  }
  function wanted(i,role,dir,stage,body){
    const l=link(i,role,dir,stage);bytesEq(l.body,body,"actual "+stage+" "+dir);return l;
  }
  const qr=t=>ascii("R "+t+"\n"), tok=BigInt("0x"+p.K);
  try{
    wanted(0,"cdc","TX","J0",qr(p.tags[0]));
    const b0=decode(link(1,"cdc","RX","J0").body,o), g=b0.liveG;
    ck(g>0&&g<0xffffffff,"old generation zero or would wrap");
    equal(b0.challenge,parseInt(p.tags[0],16),"J0 tag");framePrefix(b0,o,0,g,tok);
    wanted(2,"cdc","TX","arm",ascii("A "+p.K+"\n"));
    wanted(3,"cdc","RX","arm",ascii("K "+p.K+"\n"));
    wanted(4,"cdc","TX","J1",qr(p.tags[1]));
    const j1=link(5,"cdc","RX","J1"), b1=decode(j1.body,o);
    equal(b1.challenge,parseInt(p.tags[1],16),"J1 tag");framePrefix(b1,o,1,g,tok);
    ck(u64(b1,"uptimeUs")>u64(b0,"uptimeUs"),"J1 target uptime did not advance");
    const a1=wanted(6,"midi","TX","MIDI TX 903C51",j.oneA1WriteHex);
    t0=a1.end;deadline=t0+j.aggregateDeadlineFromA1WriteReturnUs;
    ck(t(deadline),"invalid aggregate deadline");
    ck(d&&Array.isArray(d.attempted),"missing raw readiness mapping");
    if(d.a1WriteFrame!==undefined&&d.a1Frame!==undefined)
      equal(d.a1WriteFrame,d.a1Frame,"conflicting declared A1 frame indices");
    equal(d.a1WriteFrame??d.a1Frame,6,"declared actual A1 write frame");
    equal(d.t0,t0,"declared t0 vs A1 syscall return");equal(d.D,deadline,"declared absolute deadline");
    let lastWait=null, up=u64(b1,"uptimeUs");
    for(let i=1;i<=j.maxAttempts;i++){
      const label="J2#"+i, req=7+2*(i-1), rep=req+1, tag=tries[i-1];
      const tx=wanted(req,"cdc","TX",label,qr(tag));
      ck(tx.start>=t0&&tx.start<deadline&&tx.end<=deadline,label+" request missed aggregate deadline");
      if(lastWait!==null)ck(tx.start-lastWait>=j.minimumGapAfterBOnlyUs,
        label+" spacing after last raw complete WAIT: "+(tx.start-lastWait)+" µs < 25000");
      const rx=link(rep,"cdc","RX",label);
      ck(rx.end<=deadline,label+" last fragment arrived after absolute deadline by "+(rx.end-deadline)+" µs");
      ck(rx.end-tx.end<=response,label+" exceeded per-frame response bound");
      const s=decode(rx.body,o);
      const n=parseInt(tag,16);equal(s.challenge,n,label+" crossed/stale challenge");
      const now=u64(s,"uptimeUs");ck(now>up,label+" target uptime not strictly advancing");up=now;
      const wait=s.nrow===1, out=wait?"WAIT_B":"READY_A1";
      if(!wait)equal(s.nrow,4,label+" invalid partial or extra READY rows");
      let expect=j1.body;
      for(const field of ["challenge","uptimeUsLo","uptimeUsHi"]){
        expect=wordHex(expect,o.headerLE32.indexOf(field),s[field]);
      }
      if(!wait){
        const vals={phase:2,musicRX:1,wireRouterCalls:1,xMask:3,nrow:4};
        for(const [k,v] of Object.entries(vals))expect=wordHex(expect,o.headerLE32.indexOf(k),v);
        const rowBytes=new Uint8Array(3*ROW), view=new DataView(rowBytes.buffer);
        o.rows6LE32.slice(1,4).flat().forEach((v,k)=>view.setUint32(k*4,v==="g"?g:v,true));
        expect+=asHex(rowBytes);
      }
      bytesEq(rx.body,expect,label+" exact "+out+" vs validated J1/rows");
      const obs={i,tag,requestFrame:req,replyFrame:rep,outcome:out,writeStartUs:tx.start,replyEndUs:rx.end,body:expect};
      eqFields(d.attempted[i-1],obs,["i","tag","requestFrame","replyFrame","outcome"],"declared "+label+" mapping");
      results.push(obs);
      if(wait){
        lastWait=rx.end;
        if(i===j.maxAttempts){
          equal(d.winner,null,"no winner at J2_LIMIT");equal(d.attempted.length,i,"unexpected attempts after limit");
          if(d.result!==undefined)equal(d.result,"J2_LIMIT","declared readiness result at limit");
          fail("J2_LIMIT: five complete WAIT_B replies; no A1 observation within limit");
        }
        // Unused tags are allowed only after READY or terminal stop, not counted as reads.
        if(!w[rep+1]&&d.winner===null){
          fail("J2 readiness ended after "+i+" WAIT_B: no complete READY_A1 reply");
        }
        continue;
      }
      winner=obs;nextFrameIndex=rep+1;
      equal(d.winner,i,"first actual winning ordinal");
      if(d.result!==undefined)equal(d.result,"READY_A1","declared readiness result at actual winner");
      equal(d.attempted.length,i,"readiness mappings after winner");
      for(const k of w.slice(nextFrameIndex))ck(!/^J2#/.test(k.stage??""),"extra probe after first READY_A1");
      // Preserve separately logged empty polls on the final verifier/collector boundary.
      const following=w[nextFrameIndex]?.segments?.[0]?.ioIndex??io.length;
      for(let k=used+1;k<following;k++)gap(k,label,false,true);
      // A readiness-only observation may end here; no corrected T032 witness.
      if(w[nextFrameIndex]){
        const v=w[nextFrameIndex], s=v.segments?.[0], rawStart=s?io[s.ioIndex]?.startUs:null;
        eqFields(v,{direction:"TX",role:"midi",epoch:1,hex:"903f2b"},["direction","role","epoch","hex"],"first unchanged T023 op after actual READY");
        ck(t(rawStart)&&rawStart>=rx.end,"old +7 probe began before READY was received");
      }
      for(const row of io.slice(used+1)){
        if(row.op==="write"){
          ck(row.actualHex!==j.oneA1WriteHex&&row.hex!==j.oneA1WriteHex,"extra A1 write after ready");
          ck(!/^J2#/.test(row.stage??""),"extra raw readiness write after first READY_A1");
        }
        if(!w[nextFrameIndex])ck(row.op==="read"&&row.errno===11&&row.count===null&&!row.hex,
          "unattributed operation after readiness-only capture");
      }
      return {status:"MATCH",attempts:results,winner,t0,deadline,nextFrameIndex,pollIndices};
    }
    fail("no readiness winner");
  }catch(e){
    // If a valid prefix stopped, preserve any offending partial raw record and
    // distinguish an unauthorized subsequent command from a clean stop.
    let after=used, probable=w[faultFrame];
    for(const l of probable?.segments??[])if(t(l.ioIndex)&&l.ioIndex<io.length)after=Math.max(after,l.ioIndex);
    const abandonedStage=winner?"":("J2#"+(results.length+1));
    const extraWrites=io.slice(after+1).filter(row=>row.op==="write");
    if(!probable&&results.length<j.maxAttempts&&extraWrites[0]?.stage===abandonedStage)
      extraWrites.shift(); // one captured but incomplete attempt, not a confirmed continuation
    return {status:"NOT PROVEN",reason:e.message,attempts:results,t0,deadline,faultFrame,
      ...(extraWrites.length?{unauthorizedContinuation:true}:{})};
  }
}
function expandedWire(o,p,ready){
  ck(ready?.status==="MATCH"&&ready.winner,"no independently verified J2 READY");
  const arr=wireSpec(o,p), j2=arr.findIndex(v=>v.read===2);
  const added=[];
  for(const a of ready.attempts){
    added.push({epoch:0,role:"cdc-tx",body:ascii("R "+a.tag+"\n"),read:null});
    added.push({epoch:0,role:"cdc-rx",body:a.body,read:a===ready.winner?2:null,tag:a.tag});
  }
  arr.splice(j2-1,2,...added);
  return arr;
}
function semanticMarker(w){
  const matches=w.map((x,i)=>[x,i]).filter(([x])=>x.epoch===0&&x.role==="midi-tx"&&x.body==="9f3213");
  equal(matches.length,1,"exactly one semantic cutoff marker");
  return matches[0][1];
}
function inspect043(raw,f,sha,sidecar={}){
  const no=reason=>({status:"NOT PROVEN",reason});
  let x;
  try{x=rawReadiness(raw,f,sha);}
  catch(e){x=no(e.message);}
  const ready={status:x.status,...(x.reason?{reason:x.reason}:{}),attempts:x.attempts?.map(({body,...a})=>a)??[],
    t0:x.t0??null,D:x.deadline??null,winner:x.winner?{i:x.winner.i,tag:x.winner.tag}:null,
    pollsChecked:x.pollIndices?.length??0,
    ...(x.unauthorizedContinuation?{unauthorizedContinuation:true}:{})};
  if(x.status==="MATCH"){
    try{
      const p=fromT043(raw,sha,sidecar,x,f.o), out=verdict(p,f);
      return {readiness:ready,expectedMarkerIndex:semanticMarker(expandedWire(f.o,p.p,x)),...out,
        ...(p.syntheticBindingOmitted?{nativeTiming:{status:"NOT PROVEN",reason:"socket-model timing only",
           modelQuietUs:p.quietUs,modelResponseUs:p.responseUs,nativeQuietUs:QUIET,nativeResponseUs:WAIT}}:{})};
    }catch(e){
      return {readiness:ready,transport:no(e.message),runtime:no("complete later T023 timeline not available"),lifecycle:no("complete later T020-qualified trace not available"),
        provenance:no("full receipt projection incomplete"),overall:"FULL SAME-BOOT REENTRY NOT PROVEN"};
    }
  }
  return {readiness:ready,transport:no("readiness could not prove an authorized later dialogue"),runtime:no("no full T023 runtime result"),
    provenance:no("full receipt projection incomplete"),lifecycle:no("no authoritative reentry result"),overall:"FULL SAME-BOOT REENTRY NOT PROVEN"};
}

function syntheticExpanded(base,f,m,limit=false){
  const [a,z]=base.trim().split("\n").map(JSON.parse);
  ck(a.offlineOnly&&z.offlineOnly,"fixture generator only accepts known synthetic source");
  const extraTags=["08070001","08070002","08070003","08070004"];
  a.plan.j2Ready={id:AMEND_ID,releaseSHA256:AMENDMENT,oracleSHA256:AMEND_ORACLE,extraTags};
  const tags=[a.plan.tags[2],...extraTags], frames=z.frames, io=z.io;
  const cutAt=frames[7].segments[0].ioIndex, threshold=io[cutAt].startUs, push=(m-1)*30000;
  function shift(obj){
    if(Array.isArray(obj))obj.forEach(shift);
    else if(obj&&typeof obj==="object")for(const [k,v] of Object.entries(obj)){
      if((k==="us"||k.endsWith("Us"))&&typeof v==="number"&&v>=threshold)obj[k]+=push;
      else shift(v);
    }
  }
  shift(z);
  const a1=io[frames[6].segments[0].ioIndex];
  const j1=frames[5].hex, before=decode(j1,f.o), waitWords=f.o.headerLE32;
  const word=(hex,k,n)=>wordHex(hex,waitWords.indexOf(k),n);
  const bOnly=(tag,k)=>{
    const up=u64(before,"uptimeUs")+BigInt(k);
    let s=word(j1,"challenge",parseInt(tag,16));
    s=word(s,"uptimeUsLo",Number(up&0xffffffffn));return word(s,"uptimeUsHi",Number(up>>32n));
  };
  const ops=[], packets=[], attempted=[];
  const h=z.epochs[0].handles.cdc, asRequest=tag=>ascii("R "+tag+"\n");
  for(let i=1;i<m;i++){
    const start=threshold+30000*(i-1), stage="J2#"+i, tag=tags[i-1], baseIndex=cutAt+ops.length;
    const tx=asRequest(tag), rx=bOnly(tag,i), a=rx.slice(0,326), b=rx.slice(326);
    const raw=(op,hex,startUs,us)=>({op,role:"cdc",epoch:1,openId:h.openId,fd:h.fd,stage,hex,startUs,us,
      requested:op==="write"?hex.length/2:1024,count:hex.length/2,...(op==="write"?{actualHex:hex}:{})});
    ops.push(raw("write",tx,start,start+20),raw("read",a,start+500,start+515),raw("read",b,start+700,start+720));
    const frame=(dir,us,hex,segments)=>({direction:dir,role:"cdc",epoch:1,openId:h.openId,stage,us,hex,
      transferred:hex.length/2,segments});
    packets.push(frame("TX",start+25,tx,[{ioIndex:baseIndex,offset:0,bytes:tx.length/2}]),
       frame("RX",start+725,rx,[{ioIndex:baseIndex+1,offset:0,bytes:a.length/2},{ioIndex:baseIndex+2,offset:0,bytes:b.length/2}]));
    attempted.push({i,tag,requestFrame:7+2*(i-1),replyFrame:8+2*(i-1),outcome:"WAIT_B"});
  }
  const lastTag=tags[m-1], st="J2#"+m;
  for(const [delta,x] of [[0,frames[7]],[1,frames[8]]]){
    let data=delta?word(x.hex,"challenge",parseInt(lastTag,16)):asRequest(lastTag);
    if(limit&&delta)data=bOnly(lastTag,m);
    x.stage=st;x.hex=data;x.transferred=data.length/2;
    let pos=0, segments=[];
    for(const [j,l] of x.segments.entries()){
      const raw=io[l.ioIndex], len=j===x.segments.length-1?data.length/2-pos:Math.min(data.length/2-pos,l.bytes);
      if(len<=0){
        void raw; // handled below by trimming the unused synthetic old read pieces on limit
      }else{
        raw.stage=st;raw.hex=data.slice(pos*2,(pos+len)*2);raw.count=len;
        if(!delta){raw.actualHex=raw.hex;raw.requested=len;}
        segments.push({...l,bytes:len});pos+=len;
      }
    }
    ck(pos===data.length/2,"synthetic winner length not filled");x.segments=segments;
  }
  const endUsed=frames[8].segments.at(-1).ioIndex;
  if(limit)io.splice(endUsed+1);
  for(const row of frames)for(const l of row.segments)if(l.ioIndex>=cutAt)l.ioIndex+=ops.length;
  io.splice(cutAt,0,...ops);frames.splice(7,0,...packets);
  const req=7+2*(m-1), rep=req+1;
  attempted.push({i:m,tag:lastTag,requestFrame:req,replyFrame:rep,outcome:limit?"WAIT_B":"READY_A1"});
  z.j2Ready={a1Frame:6,t0:a1.us,D:a1.us+2000000,attempted,winner:limit?null:m};
  if(limit){
    frames.splice(rep+1);z.cut={};z.epochs.splice(1);z.quietWindows.splice(1);z.completeTrafficLocal=false;
    z.errors=["synthetic J2_LIMIT"];z.snapshotsDecoded=[];
  }else{
    z.cut.markerFrame+=packets.length;
    for(const row of z.snapshotsDecoded??[])if(row.frameIndex>=7)row.frameIndex+=packets.length;
  }
  // Derived collector rows are not consumed by T044. Do not present an
  // out-of-date decoded tag alongside the actual raw synthetic frames.
  delete z.snapshotsDecoded;
  return [a,z].map(JSON.stringify).join("\n")+"\n";
}
function self044(base,f,sha,out){
  equal(sha(base),"b27bb6bae0c168f649d16e1649cf26db591918d11d6c79f64d1250e384b033e8","exact prior synthetic source");
  const raw={1:syntheticExpanded(base,f,1),2:syntheticExpanded(base,f,2),5:syntheticExpanded(base,f,5)};
  for(const m of [1,2,5]){
    const v=inspect043(raw[m],f,sha), a=v.readiness;
    ck(a.status==="MATCH"&&a.winner.i===m&&a.attempts.length===m&&v.expectedMarkerIndex===15+2*(m-1)&&
       v.transport.status==="MATCH"&&v.runtime.status==="MATCH"&&v.lifecycle.status==="NOT PROVEN",
       "positive expanded "+m+" wrong outcome: "+JSON.stringify(v));
    out("MATCH synthetic READY at "+m+"; marker "+v.expectedMarkerIndex+
        "; full transport/runtime MATCH; native provenance/lifecycle NOT PROVEN");
  }
  function change(z,k,fn){
    const row=z.frames[k], data=fn(row.hex), orig=row.segments.map(x=>x.bytes);
    row.hex=data;row.transferred=data.length/2;
    let at=0;
    for(const [i,l] of row.segments.entries()){
      const o=z.io[l.ioIndex], n=i===orig.length-1?(data.length-at)/2:Math.min(orig[i],(data.length-at)/2-(orig.length-i-1)), x=data.slice(at,at+2*n);
      at+=x.length;l.bytes=x.length/2;o.hex=x;o.count=l.bytes;
      if(o.op==="write"){o.actualHex=x;o.requested=o.count;}
    }
  }
  const word=(s,k,v)=>wordHex(s,f.o.headerLE32.indexOf(k),v);
  let num=0;
  const test=(label,fn,contains,layer="readiness",base=raw[2])=>{
    const a=base.trim().split("\n").map(JSON.parse);fn(a[0],a[1]);
    const v=inspect043(a.map(JSON.stringify).join("\n"),f,sha);
    ck(v[layer]?.status==="NOT PROVEN"&&v[layer].reason.includes(contains),label+" wrong result: "+JSON.stringify(v));
    if(layer==="transport")equal(v.readiness.status,"MATCH","later failure must preserve proven readiness");
    out("REJECT "+label+" — "+v[layer].reason);
    num++;
  };
  test("short A1 host write",(_,z)=>{z.io[z.frames[6].segments[0].ioIndex].requested=4;},"short write");
  test("fabricated t0 from projected frame clock",(_,z)=>{z.j2Ready.t0=z.frames[6].us;},"declared t0");
  test("duplicated extra tag",a=>{a.plan.j2Ready.extraTags[1]=a.plan.tags[2];},"11 distinct");
  test("reused first tag on probe two",(_,z)=>change(z,9,()=>z.frames[7].hex),"actual J2#2 TX");
  test("wrong fresh echoed tag",(_,z)=>change(z,10,h=>word(h,"challenge",0)),"crossed/stale");
  test("synthetic B-only phase hides real fault",(_,z)=>change(z,8,h=>word(h,"fault",1)),"exact WAIT_B");
  test("B-only same length with wrong row",(_,z)=>change(z,8,h=>h.slice(0,-2)+"11"),"exact WAIT_B");
  test("WAIT with A input counter already incremented",(_,z)=>change(z,8,h=>word(h,"musicRX",1)),"exact WAIT_B");
  test("wrong X72 row despite four-row READY",(_,z)=>change(z,10,h=>wordHex(h,41+2*6+5,0x904351)),"exact READY_A1");
  test("partial third row masquerades as READY",(_,z)=>change(z,10,h=>word(h.slice(0,-ROW*2),"nrow",3)),"partial or extra READY");
  test("corrupt binary header/count",(_,z)=>change(z,8,h=>word(h,"nrow",33)),"nrow exceeds");
  test("incomplete WAIT followed by a later write",(_,z)=>change(z,8,h=>h.slice(0,-2)),"frame byte length");
  test("orphaned old watch read contains a positive byte",(_,z)=>{
    const k=z.frames[9].segments[0].ioIndex, s=z.io[k-1], t=s.us+1;
    z.io.splice(k,0,{...s,startUs:t,us:t+1,count:1,hex:"fe"});
    for(const f of z.frames)for(const l of f.segments)if(l.ioIndex>=k)l.ioIndex++;
  },"unlinked raw data or operation");
  test("replayed target uptime",(_,z)=>change(z,8,h=>word(h,"uptimeUsLo",decode(z.frames[5].hex,f.o).uptimeUsLo)),"not strictly advancing");
  test("claimed winner before actual READY",(_,z)=>{z.j2Ready.winner=1;},"actual winning ordinal");
  test("wait spacing is just 24999 μs",(_,z)=>{
    const l=z.frames[8].segments.at(-1), next=z.frames[9].segments[0];
    z.io[next.ioIndex].startUs=z.io[l.ioIndex].us+24999;
  },"24999 µs");
  test("last READY fragment after total deadline",(_,z)=>{
    const last=z.frames[10].segments.at(-1).ioIndex, old=z.io[last].startUs, ms=2100000;
    const shift=(obj)=>{
      if(Array.isArray(obj))obj.forEach(shift);
      else if(obj&&typeof obj==="object")for(const [k,v] of Object.entries(obj)){
        if((k==="us"||k.endsWith("Us"))&&typeof v==="number"&&v>=old)obj[k]+=ms;
        else shift(v);
      }
    };
    shift(z);
  },"last fragment arrived after absolute deadline");
  test("more probes after exact READY",(_,z)=>{z.frames[11].stage="J2#3";},"extra probe after");
  test("unauthorized A1 resend immediately after READY",(_,z)=>{z.frames[11].hex="903c51";},"first unchanged T023 op");
  test("withheld raw WAIT reply projection",(_,z)=>{z.frames.splice(8,1);},"frame 8");
  test("old fixed marker index not valid after expanded reads",(_,z)=>{z.cut.markerFrame=15;},"cut not tied","transport",raw[5]);
  test("bad later MIDI despite valid readiness",(_,z)=>change(z,12,()=>"90452b"),"frozen wire","transport");
  test("all five B-only polls stop before cutoff",()=>{},"J2_LIMIT","readiness",syntheticExpanded(base,f,5,true));
  out("Self-test complete: 3 expanded positives, "+num+" intended negative receipts; no hardware I/O.");
  return raw[2];
}
function cli(args,read,sha,write) {
  const [cmd,r,o,a,j,path,review]=args;
  ck((args.length===6&&["self-test","example","verify"].includes(cmd))||(args.length===7&&cmd==="verify"),
    "usage: T044-checker.cjs {self-test|example|verify} T023-release.json T023-oracle.json T042-release.json T042-J2-v1.json RECEIPT.jsonl [REVIEWED.json]");
  const f=pinned042(read(r),read(o),read(a),read(j),sha);
  if(cmd==="self-test"){self044(read(path),f,sha,write);return 0;}
  if(cmd==="example"){write(syntheticExpanded(read(path),f,2));return 0;}
  const result=inspect043(read(path),f,sha,review?JSON.parse(read(review)):{});
  write(JSON.stringify(result,null,2));
  return ["readiness","provenance","transport","runtime","lifecycle"].every(k=>result[k]?.status==="MATCH")?0:1;
}
if(typeof require==="function"&&typeof module==="object"&&require.main===module){
  try{
    const fs=require("node:fs"), c=require("node:crypto");
    process.exitCode=cli(process.argv.slice(2),p=>fs.readFileSync(p,"utf8"),
      s=>c.createHash("sha256").update(s).digest("hex"),console.log);
  }catch(e){console.error("NOT PROVEN — "+e.message);process.exitCode=1;}
}
