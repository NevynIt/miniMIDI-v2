// Offline controls authored by Testing. None of these rows are native acquisition.
const {verify}=require("./T126-custody.cjs");
const {createHash}=require("node:crypto");
const hash=x=>createHash("sha256").update(x).digest("hex");
function test(bootText,oracleText,modelText){
 const q=(ok,why)=>{if(!ok)throw Error(why);};
 const model=modelText.trim().split("\n").map(JSON.parse);
 q(hash(modelText)==="3519db435f46bf7552a7a48128ad52101a418bfbb741b124cf6d3a84044a21eb","original Hardware Testing summary SHA");
 const modelExpected=[[0,false,0,0,0],[1,false,0,0,0],[2,false,1,0,0],[3,false,1,1,0],[4,false,1,1,1],[5,false,1,1,1],[6,false,2,1,1],[7,false,2,2,1],[8,false,2,2,2],[9,false,2,2,2],[10,true,2,2,2]];
 q(model.length===11&&modelExpected.every(([n,may,t,s,a])=>{
  const x=model[n], cs=y=>y.filter(Boolean).length;
  return x.kind==="named-custody-model"&&x.modelOnly===true&&x.nativeOpened===false&&x.grantCalls===0&&
   x.stagesCalled===Math.min(n+1,10)&&x.mayEnterOriginalSequence===may&&x.modeledHold===(n>=2)&&
   cs(x.rawAttempted)===t&&cs(x.rawSucceeded)===s&&cs(x.libusbAdopted)===a;
 }),"11 producer condition summaries; not actual custody rows");
 const {candidate,binding:{yd,zero}}=JSON.parse(bootText),o=JSON.parse(oracleText);
 const address=+yd.fields.devnum, norm=s=>s.replace(/ /g,"").toLowerCase();
 const dev=norm(o.deviceHex),cfg=o.configBlocks.map(z=>norm(z[1])).join("");
 const all=[], fd={fdId:1,handleId:1,fd:7};
 let t=1000;
 const row=(kind,x)=>all.push({kind,us:++t,...x});
 const timed=(kind,x)=>all.push({kind,startUs:++t,endUs:++t,...x});
 const rdev=y=>{const [rdevMajor,rdevMinor]=y.rdev.split(":").map(Number);return {rdevMajor,rdevMinor};};
 const nd=y=>({node:y.usbfsPath,nodeDev:y.usbfsDev,nodeInode:y.usbfsInode,...rdev(y)});
 const snap=(y,port,phase)=>timed("passive-identity",{...nd(y),port,phase,rootDev:y.sysDev,rootInode:y.sysInode,
  complete:true,rootReadable:true,nodeReadableChar:true,sysfsPathHex:Buffer.from(y.path).toString("hex"),
  attrsHex:Object.fromEntries(["busnum","devnum","bConfigurationValue","dev","idVendor","idProduct","bcdDevice","serial","product","speed"]
   .map(k=>[k,Buffer.from(k==="bcdDevice"?(port==="3-1"?"0302":"0231"):y.fields[k]).toString("hex")]))});
 const guard=(label)=>row("guard",{label,ok:true});
 const project=(label,iface,have)=>row("driver-projection",{label,interface:iface,exact:true,known:true,bound:true,driverNameHex:have?"7573626673":"736e642d7573622d617564696f"});
 const check=(label,iface,have)=>{
   project(label,iface,have);
   timed("named-getdriver",{...fd,label,interface:iface,request:0x41045508,rc:0,errno:0,nameTerminated:true,driverNameHex:have?"7573626673":"736e642d7573622d617564696f"});
 };
 row("plan",{collectorVersion:"T125-named-v1",custodyMode:"named-AC0-AS1-same-fd",namedDetachPossible:true,
  allowExplicitDetachAndSafeRestore:false,maxStarts:1,syntheticOnly:true,
  build:candidate.build,uf2SHA256:candidate.uf2SHA256,buildManifestSHA256:candidate.manifestSHA256,
  descriptorSHA256:candidate.descriptorSHA256,grantOracleSHA256:hash(oracleText),bootReceiptSHA256:hash(bootText),
  path:"3-1",bus:3,address,vid:"cafe",pid:"4009",bcdDevice:"0302",config:1,speed:"FS",AC:0,AS:1,
  serial:o.strings[3],product:o.strings[2],deviceHex:dev,configHex:cfg});
 row("identity",{path:"3-1",bus:3,address,sysfs:yd.path,parentInode:yd.sysInode,node:yd.usbfsPath,nodeInode:yd.usbfsInode,
  ...rdev(yd),zeroPath:"3-2",zeroAddress:42,zeroInode:zero.sysInode});
 snap(yd,"3-1","before-open");snap(zero,"3-2","before-open");
 project("pre-open-AC",0,false);project("pre-open-AS",1,false);
 row("named-open-intent",{fdId:1,handleId:1,node:yd.usbfsPath,operation:"open",flags:0xa0002,options:"O_RDWR|O_CLOEXEC|O_NOFOLLOW",mayAutoresume:true});
 timed("named-open-result",{...fd,...nd(yd),rc:7,errno:0,fstatAttempted:true,fstatRc:0,fstatErrno:0,character:true,exactFdIdentity:true});
 for(const operation of ["LIBUSB_OPTION_NO_DEVICE_DISCOVERY","libusb_init_no_discovery"])row("owner",{operation,interface:-1,rc:0});
 row("named-wrap-intent",{...fd,api:"libusb_wrap_sys_device",optionalEarlySetupHex:"8008000000000100",earlySetupObserved:false,wrapperOwnsFd:false,autoDetachEnabled:false});
 timed("named-wrap-result",{...fd,rc:0,wrapped:true,bus:0,address,speedEnum:2,portCount:0,ports:[],connectinfoFallbackCompatible:true,
  topologyWitness:"passive exact parent and held fd",wrapCanIssueEarlyGetConfiguration:true,exactFdIdentity:true,match:true});
 const ds=[["8006000100001200",dev],["8006000200007f00",cfg],["8006000300008000","04030904"]];
 for(let i=1;i<=5;i++){const b=Buffer.from(o.strings[i],"utf16le").toString("hex");ds.push(["80060"+i+"0309048000",(2+b.length/2).toString(16).padStart(2,"0")+"03"+b]);}
 for(const [setupHex,dataHex] of ds)timed("control",{handleId:1,via:"control-in",setupHex,dataHex,rc:dataHex.length/2,actualLength:dataHex.length/2,requestedLength:parseInt(setupHex.slice(12,14),16)});
 for(const i of [0,1]){
  if(i){check("AC0-recheck-before-AS1",0,true);check("before-named-AS1-after-AC0-change",1,false);}
  else check("before-named-AC0",0,false);
  const x={...fd,interface:i,request:0x8108551b,flags:1,driver:"snd-usb-audio"};
  row("named-disconnect-claim-intent",x);
  timed("named-disconnect-claim-result",{...x,rc:0,errno:0,rawSuccess:true,unbindMayAlreadyHaveOccurred:true});
  row("named-adopt-intent",{...fd,interface:i,api:"libusb_claim_interface"});
  timed("named-adopt-result",{...fd,interface:i,rc:0,errnoKnown:false,sameWrappedFd:true,autoDetachEnabled:false});
  check("after-named-"+(i?"AS1":"AC0"),i,true);
 }
 check("before-original-sequence-AC0",0,true);check("before-original-sequence-AS1",1,true);
 row("named-custody-ready",{...fd,ready:true,noGrantSentYet:true});
 guard("both-exact-raw-and-libusb-claims-before-G0");
 // Only exercise custody and ordering, not PCM semantic scoring.
 timed("control",{handleId:1,via:"control-in",label:"GET_CONFIGURATION",setupHex:"8008000000000100",rc:1,dataHex:"01"});
 timed("control",{handleId:1,via:"control-in",label:"G0",setupHex:"c051365401028000",rc:128});
 timed("control",{handleId:1,via:"libusb_control_transfer",label:"GRANT",setupHex:"405e341201020000",rc:0});
 timed("control",{handleId:1,via:"libusb_set_interface_alt_setting",label:"SET_INTERFACE_1_initial",setupHex:"010b010001000000",rc:0});
 snap(yd,"3-1","after-sequence-before-cleanup");snap(zero,"3-2","after-sequence-before-cleanup");
 row("named-custody-finish",{...fd,rawAttempted:[true,true],rawSuccess:[true,true],libusbAdopted:[true,true],unreaped:false,
  heldUntilProcessExit:true,explicitReleaseOrRebind:false,kernelCleanupProven:false,exitMayReleaseCancelOrSelectAlt0:true});
 const make=(r,extra={},line="")=>{
   const raw=r.map(x=>JSON.stringify(x)).join("\n")+"\n"+line;
   const status={rc:0,workerStarted:true,workerExitObserved:true,explicitReleaseOrRebind:false,exitEffectsMayBeUnobserved:true,
     stdoutSHA256:hash(raw),stdoutSize:Buffer.byteLength(raw),timedOut:false,interrupted:false,killError:null,...extra};
   return verify(raw,status,bootText,oracleText,{synthetic:true});
 };
 const match=x=>x.custody==="MATCH"&&x.runScope.startsWith("MATCH")&&x.native==="NOT PROVEN";
 function mutant(k,fn,opts={},fragment=""){const r=JSON.parse(JSON.stringify(all));return make(fn(r)||r,opts,fragment);}
 const one=(r,k,iface)=>r.find(x=>x.kind===k&&(iface===undefined||x.interface===iface));
 q(match(make(all)),"exact fallback and AC0→AS1 receipt happy path");
 q(match(mutant("bus3",r=>{Object.assign(one(r,"named-wrap-result"),{bus:3,portCount:1,ports:[1],connectinfoFallbackCompatible:false});})),"actual positive bus/port unaffected");
 const neg=[
  ["bad fstat",r=>{one(r,"named-open-result").nodeInode++;},"NOT PROVEN"],
  ["wrap not same FD",r=>{one(r,"named-wrap-result").fd++;},"NOT PROVEN"],
  ["ordinary wrapper accounting missing",r=>{delete one(r,"named-wrap-intent").optionalEarlySetupHex;},"NOT PROVEN"],
  ["bad CONNECTINFO fallback",r=>{Object.assign(one(r,"named-wrap-result"),{portCount:1,ports:[1]});},"NOT PROVEN"],
  ["foreign named flag",r=>{one(r,"named-disconnect-claim-result",0).flags=2;},"NOT PROVEN"],
  ["AS changed after AC",r=>{one(r,"named-getdriver",1).driverNameHex="7573626673";},"NOT PROVEN"],
  ["partial AS raw denied yet GRANT present",r=>{Object.assign(one(r,"named-disconnect-claim-result",1),{rc:-1,errno:13,rawSuccess:false});},"NOT PROVEN"],
  ["AS adoption failed",r=>{one(r,"named-adopt-result",1).rc=-6;},"NOT PROVEN"],
  ["AC lost before baseline",r=>{r.find(x=>x.label==="before-original-sequence-AC0"&&x.kind==="named-getdriver").driverNameHex="736e642d7573622d617564696f";},"NOT PROVEN"],
  ["G0 before both claims",r=>{const g=r.splice(r.findIndex(x=>x.label==="G0"),1)[0];r.splice(r.findIndex(x=>x.kind==="named-adopt-intent"&&x.interface===1),0,g);},"NOT PROVEN"],
  ["fake rebind",r=>{one(r,"named-custody-finish").kernelCleanupProven=true;},"MATCH"],
  ["explicit close after attempted mutation",r=>{r.push({kind:"named-close-fd",...fd,rc:0,noCustodyAttempt:false});},"MATCH"]
 ];
 for(const [name,fn,expected] of neg){const x=mutant(name,fn);q(x.custody===expected&&x.runScope==="NOT PROVEN",name+" "+JSON.stringify(x));}
 const cut=all.findIndex(x=>x.kind==="named-disconnect-claim-intent"&&x.interface===1);
 const pending=make(all.slice(0,cut+1),{rc:-9,timedOut:true},'{"kind":"named-disconnect-claim-result"');
 q(pending.custody==="NOT PROVEN"&&pending.unbindPossible&&pending.cutoff&&pending.grantRows.length===0&&pending.cleanup.startsWith("UNKNOWN"),"cutoff preserves dangling possible mutation");
 const deniedRows=JSON.parse(JSON.stringify(all.slice(0,cut+2)));
 Object.assign(deniedRows.at(-1),{rc:-1,errno:13,rawSuccess:false});
 const denied=make(deniedRows,{rc:1});
 q(denied.custody==="NOT PROVEN"&&denied.unbindPossible&&denied.grantRows.length===0&&denied.cleanup.startsWith("UNKNOWN"),"partial AS permission failure no grant seen");
 return {originalModelSummariesChecked:model.length,authoredModelMatches:2,authoredRejectOrPartial:neg.length+2};
}
module.exports={test};
if(require.main===module){
 const fs=require("node:fs"),args=process.argv.slice(2);
 try{if(args.length!==3)throw Error("usage: node T126-selftest.cjs boot-prior-for-model.json T069-p1g1.json T125-custody-model.jsonl");
 console.log(JSON.stringify(test(...args.map(p=>fs.readFileSync(p,"utf8")))));}
 catch(e){console.error(e.message);process.exitCode=1;}
}
