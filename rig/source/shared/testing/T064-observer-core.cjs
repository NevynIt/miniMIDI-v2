// T064 offline SRAM decoder only. No USB/command I/O.
"use strict";
const SRAM_START = 0x20000000, SRAM_END = 0x20042000;
const fields = {phase:[1,2,4],fault:[1,2,4],setup_seq:[4],tag:[4],epoch:[4],pending:[4],
  configuration:[4],started:[8],last:[8],unsafe_history:[1],matched_context:[1]};
const req = (x,s) => {if(!x) throw Error(s);};
const same = (a,b) => JSON.stringify(a)===JSON.stringify(b);
const u32 = n => Number.isInteger(n) && n>=0 && n<=0xffffffff;
const word = (x,label) => {
  const n=typeof x==="string"&&/^0x[0-9a-f]{1,8}$/i.test(x)?Number(x):x;
  req(u32(n),label+": expected uint32 value");
  return n;
};
function checkedLayout(l){
  const a=word(l.record.address,"observer address"), b=word(l.cookie.address,"cookie address");
  req(Number.isInteger(l.record.bytes)&&l.record.bytes>0&&l.record.bytes<=64,"invalid record size");
  req(l.cookie.bytes===8 && b%4===0,"invalid RAM cookie span");
  const spans=[[a,a+l.record.bytes],[b,b+8]].sort((p,q)=>p[0]-q[0]);
  req(spans[0][1]<=spans[1][0]&&spans.every(([s,e])=>s>=SRAM_START&&e<=SRAM_END),"record/cookie overlap or outside canonical SRAM");
  const need=new Set(), mapped=new Set(), fs=l.record.fields;
  for(const [s,e] of spans) for(let n=s-s%4;n<e;n+=4) need.add(n);
  req(Array.isArray(l.windows)&&l.windows.length>0,"exact fixed windows missing");
  const ws=l.windows.map((w,i)=>{
    const address=word(w.address,"window "+i), n=w.count;
    req(address%4===0&&w.widthBits===32&&Number.isInteger(n)&&n>0&&n<=16,"invalid fixed SRAM word window");
    for(let k=0;k<n;k++){
      const here=address+k*4;
      req(need.has(here)&&!mapped.has(here),"extra, overlapping or out-of-scope word in layout");
      mapped.add(here);
    }
    return {address,widthBits:32,count:n};
  });
  req(mapped.size===need.size&&mapped.size*4<=64,"incomplete SRAM windows or per-set bound exceeded");
  const occupied=new Set();
  for(const [k,sizes] of Object.entries(fields)){
    const f=fs[k];
    req(f&&Number.isInteger(f.offset)&&f.offset>=0&&sizes.includes(f.bytes)&&
      f.offset+f.bytes<=l.record.bytes,"missing/out-of-bounds offset or wrong width for "+k);
    for(let i=f.offset;i<f.offset+f.bytes;i++){
      req(!occupied.has(i),"overlapping field "+k);occupied.add(i);
    }
  }
  const {IDLE,OBSERVED,NONE}=l.enums;
  const fits=(n,bytes)=>u32(n)&&n<2**(bytes*8);
  req(fits(IDLE,fs.phase.bytes)&&fits(OBSERVED,fs.phase.bytes)&&IDLE!==OBSERVED&&fits(NONE,fs.fault.bytes),
      "missing/invalid exact enum values");
  return {a,b,ws,fs,enumValues:{IDLE,OBSERVED,NONE},bytesPerSet:mapped.size*4};
}
function decodeSet(set,m){
  req(Array.isArray(set)&&set.length===m.ws.length,"wrong number of actual read groups");
  const data=new Map(), nums=[];
  for(const [i,g] of set.entries()){
    const q=m.ws[i], address=word(g.address,"actual read address");
    req(address===q.address&&g.widthBits===q.widthBits&&g.count===q.count&&Array.isArray(g.words)&&g.words.length===q.count,
        "read group "+i+" failed its exact address/width/count");
    for(const [k,w] of g.words.entries()){
      const n=word(w,"actual read word"); nums.push(n);
      for(let j=0;j<4;j++)data.set(address+4*k+j,(n>>>(8*j))&255);
    }
  }
  const uint=(a,n)=>{
    let v=0n;
    for(let j=0;j<n;j++,a++) {req(data.has(a),"absent raw byte");v|=BigInt(data.get(a))<<BigInt(8*j);}
    return n===8?v:Number(v);
  };
  const val={};
  for(const k of Object.keys(fields))val[k]=uint(m.a+m.fs[k].offset,m.fs[k].bytes);
  req([0,1].includes(val.unsafe_history)&&[0,1].includes(val.matched_context),"noncanonical boolean field");
  return {cookie:uint(m.b,8),val,nums};
}
function observe(layout,pre,post){
  let p=null,q=null;
  try {
    const m=checkedLayout(layout);
    req(Array.isArray(pre)&&Array.isArray(post)&&pre.length===2&&post.length===2,"two complete pre and post sets required");
    req(m.bytesPerSet*4<=256,"total SRAM read budget exceeded");
    const a=pre.map(s=>decodeSet(s,m)), b=post.map(s=>decodeSet(s,m));
    req(same(a[0].nums,a[1].nums)&&same(b[0].nums,b[1].nums),"a read pair is inconsistent");
    p=a[0];q=b[0];
    const V=m.enumValues, P=p.val, Q=q.val;
    const clean=x=>x.fault===V.NONE&&x.unsafe_history===0&&x.pending===0;
    req(p.cookie!==0n&&p.cookie===q.cookie,"zero or changed boot cookie");
    req(P.phase===V.IDLE&&clean(P)&&P.epoch>=1&&P.tag===0&&P.matched_context===0&&P.setup_seq<0xffffffff,
        "baseline is not clean IDLE or sequence is exhausted");
    req(Q.phase===V.OBSERVED&&clean(Q)&&Q.matched_context===1&&Q.configuration===1,
        "post-state is not clean, configured and matched OBSERVED");
    req(Q.epoch===P.epoch&&Q.setup_seq===P.setup_seq+1&&Q.tag===Q.setup_seq,"epoch, setup increment or tag mismatch");
    req(Q.started>0n&&Q.last>=Q.started&&Q.last-Q.started<250000n,"expired/invalid target interval");
    return {status:"MATCH",bytes:m.bytesPerSet*4,cookie:p.cookie.toString(16).padStart(16,"0"),
      oldSeq:P.setup_seq,tag:Q.tag,epoch:Q.epoch,targetElapsedUs:Number(Q.last-Q.started)};
  }catch(e){return {status:"NOT PROVEN",reason:e.message};}
}
if(typeof module!=="undefined") module.exports={observe};
