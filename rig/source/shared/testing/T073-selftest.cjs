// T073 independent authored examples, no collector/device/runtime acquisition.
"use strict";
function selftest(api,f){
  const {verify}=api;
  const RELEASE="345a3e48387c8918b0e913e00290c7017045e0e380901280428368913ceca245", ORACLE="1f8489161ad0ed8d1fafff4e262de538a8ab05008c4b1278f04d5c1aee8be39b";
  const P1R="e908a0de85089ecb7feee028d49c72f205284f59568f5c9b5aecc8b9d65714b3", P1O="75910e4d4e3feb6c3a4b025b331f8309f3883800f9cc8da69c2969fd1cea6f95";
  const hx=n=>n.toString(16).padStart(2,"0"), hw=n=>hx(n&255)+hx(n>>>8);
  const bytes=b=>Array.from(b,hx).join("");
  const Pm=0x31533150,Gm=0x31533147;
  const words=(names,values)=>{
    const a=new Uint8Array(names.length*4), d=new DataView(a.buffer);
    for(const [k,v] of Object.entries(values)){
      const i=names.indexOf(k);if(i<0)throw Error(k);d.setUint32(i*4,v,true);
    }
    return bytes(a);
  };
  const names=f.po.snapLE32, gs=f.o.receiptLE32;
  const packP=values=>words(names,{magic4:Pm,busResetSeq:2,mountSeq:1,effectiveConfig:1,...values});
  const packG=values=>words(gs,{magicG1S1:Gm,cookieLo:0x26bb0ff4,cookieHi:0xe118116c,observerResetEpoch:7,p1BusResetSeq:2,p1MountSeq:1,effectiveConfig:1,
    preGrantDenied:10,...values});
  const bank=(scope,p,t)=>Object.fromEntries(Object.entries({ticket:t,epoch:1,p,bank:0,len:96,bankCtrl16:0x8460,epFlags:1,bufStatus:0}).map(([k,v])=>[scope+"."+k,v]));
  const first={activeStartOrd:1,firstArmOrd:2,firstTicket:100,firstEpoch:1,firstP:0,firstLen:96,firstSampleBits:0x8000};
  const firstDone={firstIrqOrd:3,firstConsumedOrd:4,firstIrqTicket:100,firstConsumedTicket:100};
  const open={asAlt:1,lastEpoch:1};
  const old={...open,...first,...firstDone,nArm:65,preloadCount:65,lastIrqTicket:163,lastConsumedTicket:163,nHwComplete:64,nSwConsumed:64};
  const e={};
  function fixture(stop){
    const ops=[], origin="synthetic-only";let time=110;
    function op(kind,fields){
      const o={kind,handle:"h1",startUs:time,endUs:time+5,...fields};time+=10;ops.push(o);return o;
    }
    const get=(setupHex,dataHex,fields={})=>op("control",{setupHex,dataHex,rc:dataHex.length/2,actualLength:dataHex.length/2,...fields});
    const ps=(n,s)=>get("c050"+hw(n)+"01000001",packP({challenge16:n,...s}));
    const g=(n,s)=>get("c051"+hw(n)+"01028000",packG({echoJ:n,...s}));
    const a=n=>op("set-alt",{call:"libusb_set_interface_alt_setting",interface:1,alt:n,rc:0,setupHex:"010b"+hw(n)+"01000000"});
    get("8008000000000100","01");
    for(const [_,setup,d] of f.o.clockControls)get(setup.replace(/ /g,"").toLowerCase(),d.replace(/ /g,"").toLowerCase());
    get("810a000001000100","00");
    e.j0=ps(0x11,{uptimeUsLo:1990});
    e.g0=g(0x12,{nowUsLo:2000,currentSetupSeq:30});
    e.grant=get("405e341201020000","",{timeoutMs:250,requestedLength:0});
    e.set=a(1);
    e.g1=g(0x13,{nowUsLo:2500,currentSetupSeq:33,gateState:3,runK:0x1234,grantSetupSeq:31,terminalTicket:31,consumeSetupSeq:32,
      grantOrd:1,consumeOrd:2,setupUsLo:2010,terminalUsLo:2200,consumeUsLo:2400,p1StartOrd:1,p1FirstTicket:100,matchedFlags:0x3f});
    get("810a000001000100","01");
    e.j1=ps(0x14,{uptimeUsLo:3000,eventOrdinal:2,...open,...first,nArm:1,preloadCount:1,...bank("live",0,100)});
    // Independently encode the known first 64 packets into raw slot vectors.
    const all=new Uint8Array(6144), d=new DataView(all.buffer);
    for(let i=0;i<3072;i++)d.setInt16(i*2,-32768+i,true);
    e.iso=op("iso",{endpoint:0x81,burstId:"one",submitRc:0,submitUs:time+1,callbackUs:time+3,pumpEndUs:time+4,
      transferStatus:0,callbackCount:1,unreaped:false,cancelled:false,slots:Array.from({length:64},(_,i)=>({burstId:"one",
        slot:i,status:0,offset:i*96,requestedLength:96,actualLength:96,capturedLength:96,dataHex:bytes(all.slice(i*96,i*96+96))}))});
    if(stop){
      e.j2=ps(0x15,{uptimeUsLo:4000,eventOrdinal:300,...old,...bank("live",64,164)});
      e.set0=a(0);get("810a000001000100","00");
      const extra=stop==="blocked"?{lastStopDisposition:4,fenceOwnedMask:1,...bank("live",64,164)}:
        {lastStopDisposition:2,lastIrqTicket:164,lastConsumedTicket:164,terminalTicket:164,terminalIrqTicket:164,terminalConsumedTicket:164,nHwComplete:65,nSwConsumed:65};
      e.j3=ps(0x16,{...old,...extra,uptimeUsLo:5000,eventOrdinal:302,asAlt:0,lastStopEpoch:1,stopEntryOrd:301,
        fenceOrd:302,stopHwOwnedMask:1,...bank("stopEntry",64,164)});
    }
    const profile={path:"3-1",bus:3,vid:"cafe",pid:"4009",bcdDevice:"0302",config:1,speed:"FS",serial:"5044187858B16B0C",product:"MiniMIDI V2 PCM IN YD p1g1"};
    const instance="invented-sysfs-parent", b={...profile,instance,address:42,nodeInstance:"invented-usbfs-node",descriptorHex:f.device+f.cfg,
      probe:{path:"3-2",bus:3,vid:"2e8a",pid:"000c",serial:"5044466888A8CC1C",address:43}};
    return {plan:{origin,us:1,releaseSHA256:RELEASE,oracleSHA256:ORACLE,p1ReleaseSHA256:P1R,p1OracleSHA256:P1O,profile,
      candidate:{build:"invented model (not native)",uf2SHA256:"42".repeat(32)},K:"1234",tags:{
        G0:["0012"],G1:["0013"],J0:["0011"],J1:["0014"],J2:stop?["0015"]:[],J3:stop?["0016"]:[]}},
      receipt:{origin,us:10000,binding:{handle:"h1",instance,before:{...b},after:{...b},openUs:100,closeUs:1000,concurrentAlsa:false},
        owners:[{op:"driver",interface:0,us:101,rc:0},{op:"claim",interface:0,us:102,rc:0},
          {op:"driver",interface:1,us:103,rc:0},{op:"claim",interface:1,us:104,rc:0}].map(o=>({...o,handle:"h1"})),
        errors:[],residual:[],ops}};
  }
  const opEdit=(o,keys,k,v)=>{
    const a=keys.indexOf(k)*8,d=o.dataHex, h=hw(v&0xffff)+hw(v>>>16);
    if(a<0)throw Error(k);o.dataHex=d.slice(0,a)+h+d.slice(a+8);
  };
  const verifyX=x=>verify(x.plan,x.receipt,f);
  const results=[];
  function want(title,x,matched,failed){
    const o=verifyX(x);
    for(const k of matched)if(o[k]?.status!=="MATCH")throw Error(title+" "+k+": "+JSON.stringify(o));
    for(const k of failed)if(o[k]?.status==="MATCH")throw Error(title+" falsely matched "+k);
    if(o.native.status==="MATCH"||o.S!==undefined)throw Error("model by implication or forbidden restart");
    results.push(title+": "+matched.join("/")+" match"+(failed.length?"; "+failed.map(k=>k+" "+o[k]?.reason).join("; "):""));
  }
  for(const [mode,yes,no] of [[null,["hostGrant","hostSET1","gate","sampleBytes","P","scope"],["A","R","B"]],
      ["blocked",["gate","P","A","B","scope"],["R"]],["retired",["gate","P","A","R","scope"],["B"]]])
    want("positive "+mode,fixture(mode),yes,no);
  const bad=(title,m,change,y,n)=>{const x=fixture(m);change(x);want(title,x,y,n);};
  bad("driver owns AS1",null,x=>x.receipt.owners[2].rc=1,["hostGrant","sampleBytes"],["ownership","gate","P","scope"]);
  bad("partial AC claim",null,x=>x.receipt.owners[1].rc=-6,["sampleBytes"],["ownership","gate","P"]);
  bad("binding changed",null,x=>x.receipt.binding.after.nodeInstance="other",["sampleBytes"],["binding","gate","P"]);
  bad("grant rc0 wrong setup",null,x=>e.grant.setupHex="405e351201020000",["sampleBytes"],["hostGrant","gate","P"]);
  bad("grant rc0 missing actual status ticket",null,()=>opEdit(e.g1,gs,"terminalTicket",0),["hostGrant","sampleBytes"],["gate","P"]);
  bad("grant rc0 hidden intervening setup",null,()=>opEdit(e.g1,gs,"consumeSetupSeq",33),["hostGrant","sampleBytes"],["gate","P"]);
  bad("unexpected GET between grant and SET1",null,x=>x.receipt.ops.splice(x.receipt.ops.indexOf(e.set),0,{...e.grant,
    startUs:e.grant.endUs,endUs:e.set.startUs,setupHex:"8008000000000100",dataHex:"01",actualLength:1,rc:1}),["hostGrant"],["gate","P","scope"]);
  bad("G1 wrong/crossed challenge",null,()=>opEdit(e.g1,gs,"echoJ",0x12),["hostGrant","sampleBytes"],["gate","P"]);
  bad("cookie drift",null,()=>opEdit(e.g1,gs,"cookieHi",5),["sampleBytes"],["gate","P"]);
  bad("P1 reset anchor changed",null,()=>opEdit(e.j1,names,"busResetSeq",3),["sampleBytes"],["gate","P"]);
  bad("expired absolute budget despite fast host",null,()=>{opEdit(e.g1,gs,"consumeUsLo",252010);opEdit(e.g1,gs,"nowUsLo",252020);},["hostGrant","hostSET1","sampleBytes"],["gate","P"]);
  bad("first-arm projection stale",null,()=>opEdit(e.g1,gs,"p1FirstTicket",99),["sampleBytes"],["gate","P"]);
  bad("grant primed an arm",null,()=>opEdit(e.g1,gs,"p1ArmsAtTerminal",1),["sampleBytes"],["gate","P"]);
  bad("wrong packet bytes",null,()=>e.iso.slots[2].dataHex="0000"+e.iso.slots[2].dataHex.slice(4),["gate"],["sampleBytes","P"]);
  bad("slot error despite exact bytes",null,()=>e.iso.slots[63].status=1,["gate"],["sampleBytes","P"]);
  bad("short slot",null,()=>e.iso.slots[0].actualLength=94,["gate"],["sampleBytes","P"]);
  bad("host transfer not reaped","blocked",()=>e.iso.unreaped=true,["gate"],["sampleBytes","P","A"]);
  bad("J3 not same p64","blocked",()=>opEdit(e.j3,names,"stopEntry.ticket",165),["P"],["A","R","B","scope"]);
  bad("B without unresolved reference","blocked",()=>opEdit(e.j3,names,"fenceOwnedMask",0),["P","A"],["R","B","scope"]);
  bad("R using fake cancellation","retired",()=>opEdit(e.j3,names,"cancelAckTicket",164),["P","A"],["R","B","scope"]);
  bad("unsafe second SET1","blocked",x=>x.receipt.ops.push({...e.set,startUs:900,endUs:905}),["sampleBytes"],["hostSET1","gate","P","scope"]);
  bad("explicit release while blocked","blocked",x=>x.receipt.owners.push({handle:"h1",op:"release",interface:1,us:995,rc:0}),["P","A","B"],["scope"]);
  bad("late raw acquisition fault kept separate","blocked",x=>x.receipt.errors.push("raw late cleanup diagnostic"),["P","A","B"],["scope"]);
  return results;
}
if(typeof module!=="undefined") module.exports={selftest};
if(typeof require==="function"&&typeof module!=="undefined"&&require.main===module){
  const c=require("node:crypto"),fs=require("node:fs"), api=require("./T073-checker.cjs");
  const args=process.argv.slice(2).map(p=>fs.readFileSync(p,"utf8"));
  for(const line of selftest(api,api.frozen(...args,s=>c.createHash("sha256").update(s).digest("hex"))))console.log(line);
}
