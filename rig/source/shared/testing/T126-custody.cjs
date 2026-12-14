// T126-v1 — offline-only custody layer for exact T125 named AC0/AS1.
// No USB node is opened here. The default T073 and measurement predicates are untouched.
const crypto = require("node:crypto");
const hash = (x) => crypto.createHash("sha256").update(x).digest("hex");
const mode = "named-AC0-AS1-same-fd";
const exact = {
  build:"T075-022524f2ba6c",
  uf2SHA256:"85d1f2a994702d7236d372734176017aec6e10e3f0c3e5b84b9e90452ab73a63",
  buildManifestSHA256:"d55af386e2a8b6a734535b573ca44fa60320c10d154f9988ea6abbbc4e11df91",
  descriptorSHA256:"a703d5f8114e1409ce6e74e5fcf0f1ab8087942402bdc19f8bbc6b477f74019c",
  oracleSHA256:"1f8489161ad0ed8d1fafff4e262de538a8ab05008c4b1278f04d5c1aee8be39b"
};
const GETDRIVER=0x41045508, DISCONNECT_CLAIM=0x8108551b, ENODATA=61;
const AUDIO="736e642d7573622d617564696f", USBFS="7573626673", CONFIG="8008000000000100";
const q=(ok,why)=>{if(!ok)throw Error(why);};
const same=(a,b)=>JSON.stringify(a)===JSON.stringify(b);
const int=x=>Number.isSafeInteger(x);
const us=x=>int(x)&&x>=0;
const digest=x=>/^[0-9a-f]{64}$/.test(x);
const hex=s=>typeof s==="string"&&/^(?:[0-9a-f]{2})*$/.test(s);
const h8=x=>x.toString(16).padStart(2,"0");
const attrs=["busnum","devnum","bConfigurationValue","dev","idVendor","idProduct","bcdDevice","serial","product","speed"];
const setupOf=x=>typeof x?.setupHex==="string"?x.setupHex.toLowerCase():"";
const isGrant=x=>x?.label==="GRANT" || setupOf(x).startsWith("405e");
const isSet1=x=>x?.label==="SET_INTERFACE_1_initial" ||
 (x?.kind==="control"&&(x.alt===1||setupOf(x)==="010b010001000000"));
const measurement=x=>x?.kind==="control"||(typeof x?.kind==="string"&&x.kind.startsWith("iso-"));
const named=x=>x?.kind?.startsWith("named-");
const safeOwner=x=>x?.kind!=="owner" || ["LIBUSB_OPTION_NO_DEVICE_DISCOVERY","libusb_init_no_discovery"].includes(x.operation);

function parse(raw){
  const rr=[]; let broken=null; let n=0;
  for(const s of raw.split("\n")){
    ++n;if(!s.trim())continue;
    try{const row=JSON.parse(s);q(row&&typeof row.kind==="string","missing kind");rr.push({row,line:n});}
    catch(e){broken??={line:n,reason:e.message};}
  }
  return {rr,broken};
}
function verify(raw, status, bootText, oracleText, options={}){
  const {rr,broken}=parse(raw), rows=rr.map(x=>x.row);
  const out={origin:options.synthetic ? "synthetic-only":"native-origin receipt (provenance separate)",
    custody:"NOT PROVEN", runScope:"NOT PROVEN", grantRows:[], set1Rows:[], firstProblem:null, earlyPossible:[],
    claimEvidence:[], cleanup:"UNKNOWN — no kernel release, retirement or rebind inferred", unbindPossible:false, native:"NOT PROVEN"};
  const mark=x=>rr[rows.indexOf(x)]?.line;
  const observed=(filter)=>rows.filter(filter).map(x=>({line:mark(x),rc:x.rc??null,startUs:x.startUs??null,endUs:x.endUs??null}));
  out.grantRows=observed(isGrant);out.set1Rows=observed(isSet1);
  out.claimEvidence=rows.filter(x=>/^named-(?:disconnect-claim|adopt)-(?:intent|result)$/.test(x.kind))
    .map(x=>({line:mark(x),kind:x.kind,iface:x.interface,fd:x.fd,rc:x.rc,errno:x.errno}));
  out.unbindPossible=out.claimEvidence.some(x=>x.kind.includes("disconnect-claim"));
  out.partialTail=broken;
  const prefixReady=rows.filter(x=>x.kind==="named-custody-ready");
  let i=0, fd=-1, last=0, readyIndex=-1, boot, p;
  const fail=(s)=>{out.firstProblem??=s;};
  const timed=(x)=>{const a=x.startUs??x.us,b=x.endUs??x.us;q(us(a)&&us(b)&&last<=a&&a<=b,"nonmonotonic/missing time at "+x.kind);last=b;};
  const next=(k)=>{const x=rows[i];q(x?.kind===k,"expected "+k+" at row "+(rr[i]?.line??"end")+"; got "+(x?.kind??"no row"));++i; timed(x);return x;};
  const fdIds=x=>x.fdId===1&&x.handleId===1&&x.fd===fd;
  // Guards don't confer success, but a failed one must stop advancement.
  const skip=()=>{while(rows[i]?.kind==="guard"){q(next("guard").ok===true,"guard stopped");}};
  const take=k=>{skip();return next(k);};
  const proj=(label,iface,have)=>{
    const x=take("driver-projection");
    q(x.label===label&&x.interface===iface&&x.exact===true&&x.known===true&&
      (have?(x.bound===true&&x.driverNameHex===USBFS):
       x.bound===true?x.driverNameHex===AUDIO:x.bound===false&&x.driverNameHex===""),"driver projection stopped: "+label);
  };
  const get=(label,iface,have)=>{
    const x=take("named-getdriver");
    q(fdIds(x)&&x.label===label&&x.interface===iface&&x.request===GETDRIVER&&x.nameTerminated===true&&
      (have?(x.rc===0&&x.errno===0&&x.driverNameHex===USBFS):
       ((x.rc===0&&x.errno===0&&x.driverNameHex===AUDIO)||(x.rc===-1&&x.errno===ENODATA&&x.driverNameHex===""))),
       "same-fd GETDRIVER stopped: "+label);
  };
  const check=(l,x,h)=>{proj(l,x,h);get(l,x,h);};
  const node=(x,y)=>x.node===y.usbfsPath&&x.nodeDev===y.usbfsDev&&x.nodeInode===y.usbfsInode&&
    [x.rdevMajor,x.rdevMinor].join(":")===y.rdev;
  const statnode=(x,y)=>node({...x,node:y.usbfsPath},y);
  const rawSnap=(x,y,phase,port)=> {
    const field=(k)=>k==="bcdDevice"?(port==="3-1"?"0302":"0231"):y.fields[k];
    return x.phase===phase&&x.port===port&&x.complete===true&&x.rootReadable===true&&
      x.nodeReadableChar===true&&x.rootDev===y.sysDev&&x.rootInode===y.sysInode&&node(x,y)&&
      x.sysfsPathHex===Buffer.from(y.path).toString("hex")&&attrs.every(k=>x.attrsHex?.[k]===Buffer.from(field(k)).toString("hex"));
  };
  try{
    q(!broken || broken.line>1,"corrupt plan");
    p=next("plan");
    q(p.collectorVersion==="T125-named-v1"&&p.custodyMode===mode&&p.namedDetachPossible===true&&
      p.allowExplicitDetachAndSafeRestore===false&&p.maxStarts===1&&p.syntheticOnly===Boolean(options.synthetic),
      "not the separately selected named policy");
    q(p.build===exact.build&&p.uf2SHA256===exact.uf2SHA256&&p.buildManifestSHA256===exact.buildManifestSHA256&&
      p.grantOracleSHA256===exact.oracleSHA256&&p.descriptorSHA256===exact.descriptorSHA256&&digest(p.bootReceiptSHA256)&&
      p.bootReceiptSHA256===hash(bootText)&&hash(oracleText)===exact.oracleSHA256,"exact reviewed boot/manifest/oracle pins missing");
    const o=JSON.parse(oracleText);
    const norm=s=>s.replace(/ /g,"").toLowerCase(), device=norm(o.deviceHex), config=o.configBlocks.map(z=>norm(z[1])).join("");
    boot=JSON.parse(bootText);
    const {yd,zero}=boot.binding;
    const address=Number(yd.fields.devnum);
    q(p.path==="3-1"&&p.bus===3&&p.address===address&&int(address)&&address>0&&address<=127&&![70,76].includes(address)&&
      yd.sysInode!==1651734&&yd.usbfsInode!==3055&&yd.path.endsWith("/3-1")&&
      yd.usbfsPath==="/dev/bus/usb/003/"+String(address).padStart(3,"0")&&yd.rdev==="189:"+(255+address)&&
      yd.fields.busnum==="3"&&yd.fields.bConfigurationValue==="1"&&yd.fields.idVendor==="cafe"&&yd.fields.idProduct==="4009"&&yd.fields.speed==="12"&&
      p.vid==="cafe"&&p.pid==="4009"&&p.bcdDevice==="0302"&&p.config===1&&p.speed==="FS"&&p.AC===0&&p.AS===1&&
      p.serial===o.strings[3]&&p.product===o.strings[2]&&yd.fields.serial===p.serial&&yd.fields.product===p.product&&
      p.deviceHex===device&&p.configHex===config&&yd.descriptorHex===device+config&&hash(Buffer.from(yd.descriptorHex,"hex"))===exact.descriptorSHA256&&
      zero.path.endsWith("/3-2")&&zero.fields.serial==="5044466888A8CC1C"&&zero.usbfsPath==="/dev/bus/usb/003/042"&&
      zero.rdev==="189:297"&&zero.sysInode===458308&&zero.usbfsInode===2425,"inexact YD/Zero manifest and boot address");
    const id=take("identity");
    q(id.path==="3-1"&&id.bus===3&&id.address===address&&id.sysfs===yd.path&&id.parentInode===yd.sysInode&&
      id.node===yd.usbfsPath&&id.nodeInode===yd.usbfsInode&&[id.rdevMajor,id.rdevMinor].join(":")===yd.rdev&&
      id.zeroPath==="3-2"&&id.zeroAddress===42&&id.zeroInode===zero.sysInode,"entry identity drift");
    q(rawSnap(take("passive-identity"),yd,"before-open","3-1")&&rawSnap(take("passive-identity"),zero,"before-open","3-2"),"inexact passive pre-open pair");
    proj("pre-open-AC",0,false);proj("pre-open-AS",1,false);
    const oi=take("named-open-intent");
    q(oi.fdId===1&&oi.handleId===1&&oi.node===yd.usbfsPath&&oi.operation==="open"&&oi.flags===0xa0002&&
      oi.options==="O_RDWR|O_CLOEXEC|O_NOFOLLOW"&&oi.mayAutoresume===true,"unqualified named open intent");
    out.earlyPossible.push("one exact device open may autoresume (not observed)");
    const or=take("named-open-result");fd=or.fd;
    q(int(fd)&&fd>=0&&fdIds(or)&&or.rc===fd&&or.errno===0&&or.fstatAttempted===true&&or.fstatRc===0&&or.fstatErrno===0&&
      or.character===true&&or.exactFdIdentity===true&&statnode(or,yd),"same-fd open/identity did not pass");
    for(const operation of ["LIBUSB_OPTION_NO_DEVICE_DISCOVERY","libusb_init_no_discovery"]){
      const ow=take("owner");q(ow.operation===operation&&ow.interface===-1&&ow.rc===0,"libusb no-discovery init failure");
    }
    const wi=take("named-wrap-intent");
    q(fdIds(wi)&&wi.api==="libusb_wrap_sys_device"&&wi.optionalEarlySetupHex===CONFIG&&wi.earlySetupObserved===false&&
      wi.wrapperOwnsFd===false&&wi.autoDetachEnabled===false,"unqualified wrap intent");
    out.earlyPossible.push("stock wrap may issue early GET_CONFIGURATION; CONNECTINFO-compatible topology fallback is not a wire trace");
    const wr=take("named-wrap-result");
    const fallback=wr.bus===0&&wr.portCount===0&&same(wr.ports,[]);
    const bus3=wr.bus===3&&((wr.portCount===0&&same(wr.ports,[]))||(wr.portCount===1&&same(wr.ports,[1])));
    q(fdIds(wr)&&wr.rc===0&&wr.wrapped===true&&wr.address===address&&wr.speedEnum===2&&(fallback||bus3)&&
      wr.connectinfoFallbackCompatible===fallback&&wr.topologyWitness==="passive exact parent and held fd"&&
      wr.wrapCanIssueEarlyGetConfiguration===true&&wr.exactFdIdentity===true&&wr.match===true,"one same-fd wrap/FS/address/topology did not pass");
    const descriptors=[["8006000100001200",device],["8006000200007f00",config],["8006000300008000","04030904"]];
    for(let n=1;n<=5;++n){const body=Buffer.from(o.strings[n],"utf16le").toString("hex");descriptors.push(["8006"+h8(n)+"0309048000",h8(2+body.length/2)+"03"+body]);}
    for(const [setup,data] of descriptors){
      const d=take("control");
      q(d.handleId===1&&d.via==="control-in"&&d.setupHex===setup&&d.dataHex===data&&
        d.rc===data.length/2&&d.actualLength===d.rc&&d.requestedLength===parseInt(setup.slice(12,14),16),"same-handle raw descriptor mismatch");
    }
    for(const iface of [0,1]){
      if(iface){check("AC0-recheck-before-AS1",0,true);check("before-named-AS1-after-AC0-change",1,false);}
      else check("before-named-AC0",0,false);
      for(const suffix of ["intent","result"]){
        const x=take("named-disconnect-claim-"+suffix);
        q(fdIds(x)&&x.interface===iface&&x.request===DISCONNECT_CLAIM&&x.flags===1&&x.driver==="snd-usb-audio","wrong fd, IF, UAPI flag or name");
        if(suffix==="result")q(x.rc===0&&x.errno===0&&x.rawSuccess===true&&x.unbindMayAlreadyHaveOccurred===true,"named ioctl failed; partial unbind possible");
      }
      const ai=take("named-adopt-intent");
      const ar=take("named-adopt-result");
      q(fdIds(ai)&&fdIds(ar)&&ai.api==="libusb_claim_interface"&&ai.interface===iface&&ar.interface===iface&&
        ar.rc===0&&ar.errnoKnown===false&&ar.sameWrappedFd===true&&ar.autoDetachEnabled===false,"same-fd libusb claim adoption failed");
      check("after-named-"+(iface?"AS1":"AC0"),iface,true);
    }
    check("before-original-sequence-AC0",0,true);check("before-original-sequence-AS1",1,true);
    const r=take("named-custody-ready");
    q(fdIds(r)&&r.ready===true&&r.noGrantSentYet===true&&prefixReady.length===1,"no unique proved custody transition");
    const entry=next("guard");
    q(entry.label==="both-exact-raw-and-libusb-claims-before-G0"&&entry.ok===true,"custody entry guard failed");
    q(!broken||broken.line>mark(entry),"corrupt row before accepted custody boundary");
    out.custody="MATCH";out.releaseFenceUs=entry.us;readyIndex=i-1;
  }catch(e){fail(e.message);}

  const tail=readyIndex>=0?rows.slice(readyIndex+1):rows;
  const ctrls=tail.filter(measurement);
  const grant=ctrls.find(isGrant), set1=ctrls.find(isSet1);
  if(out.grantRows.length||out.set1Rows.length){
    if(readyIndex<0||out.grantRows.some(x=>x.line<=mark(rows[readyIndex]))||out.set1Rows.some(x=>x.line<=mark(rows[readyIndex]))||
      ![grant,set1].filter(Boolean).every(x=>x.handleId===1&&us(x.startUs)&&us(x.endUs)&&x.startUs>=out.releaseFenceUs&&x.endUs>=x.startUs)) {
      fail("GRANT or SET1 recorded without prior exact same-fd custody");out.grantScope="VIOLATION";
    } else {
      out.grantScope="AFTER CUSTODY (G0/GRANT/SET1 wire predicates not scored here)";
    }
  } else out.grantScope="NO GRANT/SET1 ROW OBSERVED — not proof no call on cutoff";
  if(out.grantRows.length>1||out.set1Rows.length>1){fail("extra GRANT/start rows");out.grantScope="VIOLATION";}
  if(readyIndex<0&&rows.some(x=>measurement(x)&&!setupOf(x).startsWith("8006"))) {
    fail("owned control or ISO attempted without prior exact custody");out.grantScope="VIOLATION";
  }
  if(readyIndex>=0&&ctrls.some(x=>(x.kind!=="iso-slot"&&x.handleId!==1) ||
      (x.kind==="control"&&(!us(x.startUs)||x.startUs<out.releaseFenceUs))))fail("later operation changes handle or precedes custody");
  const f=rows.filter(x=>x.kind==="named-custody-finish");
  const claims=rows.filter(x=>x.kind==="named-disconnect-claim-result");
  const adopted=rows.filter(x=>x.kind==="named-adopt-result");
  const intent=rows.filter(x=>x.kind==="named-disconnect-claim-intent");
  const openCount=rows.filter(x=>x.kind==="named-open-intent").length, wrapCount=rows.filter(x=>x.kind==="named-wrap-intent").length;
  if(openCount>1||wrapCount>1||[0,1].some(i=>intent.filter(x=>x.interface===i).length>1||adopted.filter(x=>x.interface===i).length>1)||
    rows.some(x=>!safeOwner(x)))fail("alternate device open/owner operation or retry");
  if (readyIndex>=0&&tail.some(x=>(named(x)&&x.kind!=="named-custody-finish")||
      x.kind==="driver-projection"||x.kind==="owner"))fail("extra/repeated ownership stage after readiness");
  const known=new Set(["plan","identity","guard","passive-identity","owner","driver-projection","control","iso-submit","iso-cancel","iso-terminal","iso-slot","verdict","handle-lifetime",
    "named-open-intent","named-open-result","named-wrap-intent","named-wrap-result","named-getdriver","named-disconnect-claim-intent","named-disconnect-claim-result",
    "named-adopt-intent","named-adopt-result","named-custody-ready","named-custody-finish","named-close-fd"]);
  if(rows.some(x=>!known.has(x.kind))||rows.filter(x=>x.kind==="plan").length!==1)fail("unknown row or repeated plan");
  const close=rows.filter(x=>x.kind==="named-close-fd"||x.kind==="handle-lifetime");
  if (out.unbindPossible&&close.length)fail("explicit handle close or cleanup after a possible named attempt");
  else if(close.length){
    const labels=close.map(x=>x.operation??x.kind);
    qClose: {
      if(!f[0]||close.some(x=>mark(x)<=mark(f[0]))||!(same(labels,["named-close-fd"])||
        same(labels,["libusb_close_void_return_no_custody_attempt","named-close-fd"]))||
        close.at(-1).fd!==fd||close.at(-1).noCustodyAttempt!==true||close.at(-1).rc!==0) {
        fail("unclean or unpaired early close");break qClose;
      }
      out.cleanup="early caller close recorded; no kernel driver restoration inferred";
    }
  }
  if(f.length){
    const x=f[0], matches=[0,1].map(i=>intent.some(y=>y.interface===i));
    if(f.length!==1||x.fdId!==1||x.handleId!==1||x.fd!==fd||x.explicitReleaseOrRebind!==false||x.kernelCleanupProven!==false||
      typeof x.unreaped!=="boolean"||!same(x.rawSuccess,[0,1].map(i=>claims.some(y=>y.interface===i&&y.rc===0)))||
      !same(x.libusbAdopted,[0,1].map(i=>adopted.some(y=>y.interface===i&&y.rc===0)))||
      !Array.isArray(x.rawAttempted)||x.rawAttempted.length!==2||x.rawAttempted.some((yes,i)=>typeof yes!=="boolean"||
        (yes&&!matches[i])||(!yes&&claims.some(y=>y.interface===i)))||
      x.heldUntilProcessExit!==(x.rawAttempted.some(Boolean)||x.unreaped)||
      x.exitMayReleaseCancelOrSelectAlt0!==x.heldUntilProcessExit)fail("finish contradicts actual attempts/results or claims cleanup");
    if (out.unbindPossible&&!x.heldUntilProcessExit)fail("unresolved mutation intent before explicit finish");
    if (rows.some(y=>measurement(y)&&mark(y)>mark(x)))fail("USB operation after custody finish");
  }
  const exitOK=status?.workerStarted===true&&status.workerExitObserved===true&&status.explicitReleaseOrRebind===false&&
    status.exitEffectsMayBeUnobserved===true&&status.stdoutSHA256===hash(raw)&&status.stdoutSize===Buffer.byteLength(raw);
  if(!exitOK)fail("worker receipt missing, incomplete, or does not bind the original stdout");
  out.cutoff=!exitOK||status.timedOut!==false||status.interrupted!==false||status.killError!==null||!!broken;
  const post=rows.filter(x=>x.kind==="passive-identity"&&x.phase==="after-sequence-before-cleanup");
  if(readyIndex>=0){
    const {yd,zero}=boot.binding;
    const lastMeasure=ctrls.at(-1);
    if(post.length!==2||!rawSnap(post[0],yd,"after-sequence-before-cleanup","3-1")||
      !rawSnap(post[1],zero,"after-sequence-before-cleanup","3-2")||
      (lastMeasure&&mark(lastMeasure)>mark(post[0]))||!f[0]||mark(post[1])>=mark(f[0]))fail("no exact final passive observation before finish");
  }
  if(readyIndex>=0&&tail.some(x=>x.kind==="guard"&&x.ok!==true))fail("post-custody guard failed; see retained original");
  if(out.cutoff)fail("cutoff, worker status or partial terminal record unresolved");
  if(!f.length)fail("no custody finish record");
  if(status?.rc!==0)fail("worker did not return 0");
  if(!out.firstProblem&&out.custody==="MATCH"&&out.grantScope!=="VIOLATION")out.runScope="MATCH (named custody only)";
  return out;
}
module.exports={verify};
if(require.main===module){
  const fs=require("node:fs"), read=p=>fs.readFileSync(p,"utf8");
  try{
    const [raw,status,boot,oracle]=process.argv.slice(2);
    q(oracle,"usage: node T126-custody.cjs ORIGINAL.jsonl owner-status.json reviewed-boot.json T069-p1g1.json");
    console.log(JSON.stringify(verify(read(raw),JSON.parse(read(status)),read(boot),read(oracle)),null,2));
  }catch(e){console.error(e.message);process.exitCode=1;}
}
