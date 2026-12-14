/* T056 source-contract model only. Not TinyUSB, target firmware, or a grant ABI.
 * To run: evaluate in a JS shell with a log function, e.g.
 *   node -e 'eval(require("fs").readFileSync(process.argv[1],"utf8"))(console.log)' model.js
 * A successful COMMIT only models allow-list evidence; it never arms audio. */
(log => {
  const DT = 16; // arbitrary fake ticks; no proposed real deadline or wire opcode
  const p = () => ({alt:0, epoch:0, arm:0, cfg:1, reset:7, setup:0, last:0,
                   stage:"closed", fault:false, pending:null, inRefs:0,
                   setupAmbig:false, lostOldOwner:false});
  const match = (d,e) => d.pending && e.setup===d.pending.setup &&
      e.cfg===d.pending.cfg && e.reset===d.pending.reset && e.ticket===d.pending.ticket;
  const newer = d => d.setup!==d.pending.setup || d.cfg!==d.pending.cfg ||
                     d.reset!==d.pending.reset;
  function dead(d) { d.stage="dead"; d.fault=true; return false; }
  function time(d,t) {
    if(t<d.last) return dead(d);
    d.last=t;
    if(d.pending && t>=d.pending.expiry) return dead(d);
    return !d.fault;
  }
  function dispatch(d,k,e={}) {
    const t=e.t??d.last;
    if(!time(d,t)) return false;
    switch(k) {
    case "setup-detector":
      ++d.setup;
      // Observe this at native ingress BEFORE reset_ep0 can erase active.
      d.setupAmbig=!!(e.oldInActive || e.oldOutActive || e.rawOldStatus);
      if(d.setupAmbig && e.unresolvedAbort) d.lostOldOwner=true;
      if(d.pending) return dead(d);
      return false;
    case "reset-detector":
    case "config-loss":
      if(k==="reset-detector") ++d.reset;
      else d.cfg=0;
      if(d.pending) return dead(d);
      return false;
    case "start-candidate": // actual accepted and dequeued SETUP, not just callback
      if(d.stage!=="closed" || !e.validOutNoData || !e.successfulSetupEnqueue ||
         e.dequeued!==d.setup || d.cfg!==1 || d.epoch || d.alt || d.arm ||
         e.rawSetup || e.rawReset || e.ep0Busy || d.inRefs ||
         d.setupAmbig || d.lostOldOwner) return dead(d);
      d.pending={setup:d.setup,cfg:d.cfg,reset:d.reset,ticket:1,expiry:t+DT};
      d.stage="staged"; return false;
    case "submit":
      if(d.stage!=="staged" || newer(d) || !match(d,e) ||
         e.address!==0x80 || e.bytes!==0 || !e.fromStatusScheduler ||
         !e.writtenToBank || e.bank!==0 || !e.available || !e.full || !e.data1 ||
         e.rawSetup || e.rawReset || e.oldRef || d.inRefs) return dead(d);
      d.stage="owned"; return false;
    case "irq":
      // An initial IRQ status sample exposing any co-pending SETUP/RESET
      // kills the candidate despite ordinary driver's BUFF_STATUS-first order.
      if(d.stage!=="owned" || newer(d) || !match(d,e) ||
         e.address!==0x80 || e.bytes!==0 || e.bank!==0 || !e.bufferStatus ||
         e.available || e.full || e.rawSetup || e.rawReset || e.oldRef ||
         !e.driverSuccess) return dead(d);
      d.stage="irq"; return false;
    case "enqueue":
      if(d.stage!=="irq" || newer(d) || !match(d,e) ||
         e.address!==0x80 || e.bytes!==0 || !e.success ||
         !e.actualQueueInsertion || e.overflow || d.inRefs) return dead(d);
      d.inRefs=1; d.stage="queued"; return false;
    case "consume":
      if(d.stage!=="queued" || newer(d) || !match(d,e) ||
         e.address!==0x80 || e.bytes!==0 || !e.success || !e.matchedDequeued ||
         d.inRefs!==1 || e.anotherRef || e.rawSetup || e.rawReset ||
         !e.controlOwnerMatch || !e.foregroundReturned) return dead(d);
      d.inRefs=0; d.stage="eligible-model"; return true;
    case "public-ack":
    case "tick":
      return false; // no effect regardless of callback name or matching time
    case "other-ep0-in":
      if(d.pending) return dead(d);
      ++d.inRefs; return false;
    default: throw Error("unknown model edge "+k);
    }
  }
  const exact={setup:1,cfg:1,reset:7,ticket:1,address:0x80,bytes:0,bank:0};
  const trace=[
    ["setup-detector",{}],
    ["start-candidate",{validOutNoData:true,successfulSetupEnqueue:true,dequeued:1}],
    ["submit",{...exact,fromStatusScheduler:true,writtenToBank:true,available:true,full:true,data1:true}],
    ["irq",{...exact,bufferStatus:true,driverSuccess:true}],
    ["enqueue",{...exact,success:true,actualQueueInsertion:true}],
    ["consume",{...exact,success:true,matchedDequeued:true,controlOwnerMatch:true,foregroundReturned:true}]
  ];
  function run(steps) {
    const d=p(); let yes=0;
    steps.forEach(([k,e],i)=>{if(dispatch(d,k,{t:i,...e}))++yes;});
    if(d.arm || d.alt || d.epoch) throw Error("audio state changed");
    return {d,yes};
  }
  let count=0;
  function check(name, steps, want) {
    const r=run(steps);
    if((r.yes===1 && r.d.stage==="eligible-model")!==want || r.yes>1)
      throw Error("unexpected eligibility: "+name);
    ++count; log(name+" => "+(want?"eligible annotation":"closed"));
  }
  const tweak=(n,e)=>trace.map(([k,a],i)=>[k,i===n?{...a,...e}:a]);
  const insert=(n,k,e={})=>[...trace.slice(0,n),[k,e],...trace.slice(n)];
  check("matched native positive (modeled)",trace,true);
  check("public ACK only",[...trace.slice(0,2),["public-ack",{}]],false);
  check("missing status terminal",trace.slice(0,5),false);
  check("queued status has no terminal before expiry",[
      ...trace.slice(0,5),["tick",{t:DT+1}]],false);
  check("prior IN ref at SETUP",insert(1,"other-ep0-in"),false);
  check("old EP0 IN still active at setup ingress",tweak(0,{oldInActive:true}),false);
  check("old EP0 OUT still active at setup ingress",tweak(0,{oldOutActive:true}),false);
  check("old EP0 status latched before setup ingress",tweak(0,{rawOldStatus:true}),false);
  check("unresolved prior abort, later apparent free bank",[
    ["setup-detector",{oldInActive:true,unresolvedAbort:true}],
    ...trace.map(([k,a],i)=>[k,i===1?{...a,dequeued:2}:i>1?{...a,setup:2}:a])
  ],false);
  check("older control superseded before dispatch",insert(1,"setup-detector"),false);
  check("coincident IRQ SETUP",tweak(3,{rawSetup:true}),false);
  check("coincident IRQ RESET",tweak(3,{rawReset:true}),false);
  check("older wrong ticket IRQ",tweak(3,{ticket:2}),false);
  check("older ambiguous same endpoint bank",tweak(3,{oldRef:true}),false);
  check("new raw SETUP before submit",tweak(2,{rawSetup:true}),false);
  check("new raw SETUP before foreground consume",tweak(5,{rawSetup:true}),false);
  check("unprocessed RESET before foreground consume",tweak(5,{rawReset:true}),false);
  check("wrong control owner at consume",tweak(5,{controlOwnerMatch:false}),false);
  check("wrong result at IRQ",tweak(3,{driverSuccess:false}),false);
  check("wrong result at queue",tweak(4,{success:false}),false);
  check("wrong result at dequeue",tweak(5,{success:false}),false);
  check("old or wrong EP0 direction",tweak(5,{address:0}),false);
  check("bad non-ZLP length",tweak(4,{bytes:1}),false);
  check("status not offered to hardware",tweak(2,{writtenToBank:false}),false);
  check("wrong status DATA PID at bank publish",tweak(2,{data1:false}),false);
  check("is a control data submit, not status",tweak(2,{fromStatusScheduler:false}),false);
  check("SET_ADDRESS direct ZLP cannot borrow the grant",tweak(2,{fromStatusScheduler:false,setup:2}),false);
  check("failed setup enqueue",tweak(1,{successfulSetupEnqueue:false}),false);
  check("failed actual completion enqueue",tweak(4,{actualQueueInsertion:false}),false);
  check("sidecar overflow",tweak(4,{overflow:true}),false);
  check("other enqueued ref still outstanding",tweak(5,{anotherRef:true}),false);
  check("foreground never returns",tweak(5,{foregroundReturned:false}),false);
  check("real reset after status staged",insert(2,"reset-detector"),false);
  check("real new setup after IRQ",insert(4,"setup-detector"),false);
  check("configuration loss during in-flight status",insert(3,"config-loss"),false);
  check("expiry with delayed successful completion",tweak(5,{t:DT+1}),false);
  check("clock regression at completion",tweak(5,{t:3}),false);
  check("no-data OUT setup required",tweak(1,{validOutNoData:false}),false);
  check("duplicate terminal cannot leave model eligible",[
      ...trace,["consume",{...trace[5][1]}]],false);
  check("reset after model eligibility clears it",[...trace,["reset-detector",{}]],false);
  check("superseding request after eligibility clears it",[...trace,["setup-detector",{}]],false);
  log("PASS "+count+" modeled EP0 attribution cases; NO implementation, native or claim proof");
})
