"use strict";
const $ = id => document.getElementById(id);
const fmt = n => n.toLocaleString("en-US");
const data = JSON.parse($("data").textContent);
const names = ["Gain", "Blend", "Feedback"];
const pages = ["Voice", "Space"];
const modes = ["Lua omitted", "Bind & close", "Parked", "Live · reused table", "Live · new table"];
const walk = [
  "B4 is down on the keyboard. Voice is showing gain.",
  "Shift + Select opens Space. The sixth pad sets blend to 80.",
  "Back on Voice, a second controller sets blend to 32.",
  "Space now lights 32, the applied value. B4 is still held.",
  "Both callbacks are live. K2 brings feedback up to 63.",
  "Space loops forever. Its instruction hook stops it. Feedback stays at 63.",
  "The native K2 binding reaches 64. B4 releases normally.",
  "Voice still runs its own callback. Blend reaches 33.",
  "Press B4, add sustain, release the key and switch to Space.",
  "A second loop hits the limit. Panic clears the pedal, voices and echo.",
  "Resume Atlas and restore Space. Its new callback reaches 63.",
  "Both Lua states are closed. Atlas continues with the last settings.",
];
function row(id, fields) {
  const tr = $(id).insertRow();
  fields.forEach(x => tr.insertCell().textContent = x);
}
Object.values(data.host.profiles).forEach((r, i) => row("results", [
  modes[i], r.turn_p50.toFixed(2), r.work_max.toFixed(2), r.jitter_p99.toFixed(2),
  r.misses, r.gc_max.toFixed(2), fmt(r.heap_peak) + " B",
]));
Object.entries(data.arm).forEach(([cpu, r]) => {
  const c = r.thumb_instructions;
  row("arm", [cpu === "cortex-m33" ? "RP2350 · M33" : "RP2040 · M0+",
    ...[c.direct,c.warm_callback,c.open_both,c.switch_six_edges,c.runaway_close,c.panic,c.next_atlas_block].map(fmt)]);
});
async function start() {
  const m = await AtlasSurfaces({noInitialRun:true});
  const read = m.cwrap("readout","string",[]);
  const source = m.cwrap("source","string",["number"]);
  const install = m.cwrap("installPage","number",["number","number","string"]);
  const canvas = $("scope");
  const ctx = canvas.getContext("2d");
  let s, current = -1, scripts, pressed, mode, action, running, due, clock;
  function advance(blocks, workload) {
    m._advance(blocks, workload);
    // A throttled output clock must not queue a backlog behind the controls.
    if (!LabSound.enabled || LabSound.queued > 0.18) return;
    const at = m._recent() >> 1;
    const mono = Float32Array.from(m.HEAP16.subarray(at, at + blocks * 64), x => x / 32768);
    LabSound.pcm(mono);
  }
  function fresh(profile=1) {
    LabSound.stop();
    if (!m._fresh(profile)) throw Error("Atlas setup failed");
    scripts = [source(0),source(1)];
    current = -1;
    pressed = false;
    mode = "free";
    running = false;
    action = -1;
    clock = performance.now();
    $("editor").open = false;
    $("notice").textContent = "The bindings are installed. Both Lua states have closed.";
  }
  function signal() {
    const offset = m._wave() >> 1;
    ctx.clearRect(0,0,1200,128);
    ctx.strokeStyle = "#234943";
    ctx.lineWidth = 2;
    ctx.beginPath();
    for(let i=0;i<1200;i+=75) {ctx.moveTo(i,0);ctx.lineTo(i,128);}
    ctx.moveTo(0,64);ctx.lineTo(1200,64);ctx.stroke();
    ctx.strokeStyle = "#cef993";
    ctx.lineWidth = 3;
    ctx.beginPath();
    for(let i=0;i<256;i++){
      const index=(s.block%4*64+i)%256;
      ctx.lineTo(i*1200/255,64-61*m.HEAP16[offset+index]/32768);
    }
    ctx.stroke();
  }
  const lamp = (el,on) => el.setAttribute("aria-pressed",Boolean(on));
  function paint() {
    s=JSON.parse(read());
    const p=s.page;
    const active=!!s.enabled[p];
    if(p!==current) {
      current=p;
      $("code").value=scripts[p];
    }
    $("phase").textContent=mode==="walk" ? "Rescue · "+(action+1)+" / 12" : mode==="pass" ? "MIDI replay" : "Guided replay";
    $("auto").textContent=mode==="walk" && running?"Pause replay":mode==="walk"&&action<11?"Continue":"Run rescue";
    $("next").textContent=mode==="walk"&&action===11?"Finish":"Next step →";
    $("panic").textContent=s.panic?"Resume":"Panic";
    $("transport").textContent=s.panic?"Panic · stopped":"Atlas · step "+(s.step+1)+" / 32";
    $("voices").textContent=fmt(s.block*64)+" frames · "+s.voices+(s.voices===1?" voice":" voices");
    $("revision").textContent="Applied "+s.revision;
    $("keys").textContent=s.keys?(s.pedal&&!pressed?"B4 sustained":s.keys===1?"B4 held":s.keys+" keys"):"Keys released";
    $("params").textContent="Gain "+s.values[0]+" · Blend "+s.values[1]+" · FX "+s.values[2];
    $("heap").textContent=fmt(s.heap)+" B";
    $("contexts").textContent=fmt(s.contexts)+" B";
    $("calls").textContent=fmt(s.calls);
    $("faults").textContent=fmt(s.faults);
    $("pageName").textContent=pages[p]+" / K2";
    $("enable").textContent=active?"Close Lua":"Enable Lua";
    $("mode").classList.toggle("fault",!!s.fault);
    $("mode").textContent=s.fault?"Direct · "+["","load error","timed out","memory","error","bad result"][s.fault]:
        active?"Lua live":s.resident?"Parked":"Direct";
    $("padsLabel").textContent=names[s.main]+" presets";
    $("lamp").textContent=s.lamp<0?"Between presets":"Pad "+(s.lamp+1)+" active";
    lamp($("voice"),p===0);
    lamp($("space"),p===1);
    $("key").textContent=pressed?"Release B4":"Hold B4";
    lamp($("key"),pressed);
    lamp($("pedal"),s.pedal);
    [s.main,s.motion].forEach((parameter,i)=>{
      const el=$("k"+(i+1)), value=s.values[parameter];
      el.querySelector("small").textContent="K"+(i+1)+" · "+names[parameter];
      el.querySelector(".value").textContent=value;
      el.querySelector("i").style.width=value*100/127+"%";
    });
    [...$("pads").children].forEach((el,i)=>{
       el.textContent=s.pads[i];
       lamp(el,s.lamp===i);
    });
    [...$("pattern").children].forEach((el,i)=>el.classList.toggle("on",!s.panic&&s.step===i));
    $("device").disabled=!!s.panic||mode==="pass";
    $("edit").disabled=mode==="pass";
    signal();
  }
  const midi=(port,status,a,b)=>m._eventMidi(port,status,a,b);
  function manual() {
    if(mode==="pass") $("compareResult").textContent="Replay interrupted.";
    if(mode!=="free") clock=performance.now();
    mode="free"; running=false;
    $("tip").textContent="Break a Lua callback, release a held note and recover from Panic.";
  }
  function edit(fn){
    return ()=>{manual();fn();paint();};
  }
  for(let i=0;i<32;i++) $("pattern").append(document.createElement("i"));
  for(let i=0;i<8;i++){
    const button=document.createElement("button");
    button.onclick=edit(()=>{midi(1,144,i,127);midi(1,128,i,0);});
    $("pads").append(button);
  }
  for(let k=1;k<=2;k++){
    const el=document.createElement("div");
    el.id="k"+k; el.className="control";
    el.innerHTML='<small class="keyvalue"></small><div class="row between"><button>−</button><span class="value"></span><button>+</button></div><div class="meter"><i></i></div>';
    el.querySelectorAll("button").forEach((b,i)=>{
      b.setAttribute("aria-label",(i?"Increase":"Decrease")+" K"+k);
      b.onclick=edit(()=>midi(1,176,47+k,i?1:127));
    });
    $("knobs").append(el);
  }
  $("voice").onclick=edit(()=>m._selectPage(0));
  $("space").onclick=edit(()=>m._selectPage(1));
  $("key").onclick=edit(()=>{
    pressed=!pressed;
    midi(0,pressed?144:128,71,pressed?95:0);
  });
  $("pedal").onclick=edit(()=>midi(0,176,64,s.pedal?0:127));
  $("external").onclick=edit(()=>midi(0,176,1,32));
  $("panic").onclick=edit(()=>{
    const key=s.panic?91:81;
    midi(1,144,98,127);midi(1,144,key,127);midi(1,128,key,0);midi(1,128,98,0);
    pressed=false;
    LabSound.stop();
    advance(4,0);
  });
  $("restart").onclick=edit(()=>{fresh();$("compareResult").textContent="Ready for a fresh pass.";});
  $("code").oninput=()=>{scripts[s.page]=$("code").value;};
  function apply(live) {
    const size = new TextEncoder().encode(scripts[s.page]).length;
    if (!size || size > 2048) {
      $("notice").textContent="Enter a Lua page of 1–2,048 bytes. Nothing changed.";
      return;
    }
    const ok=install(s.page,+live,scripts[s.page]);
    $("notice").textContent=!ok?"Page rejected. The last direct bindings still work.":
      live?"K2 now runs this page’s callback. Try + or −.":"Lua closed for this page. Its bindings stay active.";
  }
  $("enable").onclick=edit(()=>{
    if (!s.enabled[s.page]) return apply(true);
    m._closePage(s.page);
    $("notice").textContent="Lua closed. The applied bindings stay active. Your draft is unchanged.";
  });
  $("commit").onclick=edit(()=>apply(false));
  $("live").onclick=edit(()=>apply(true));
  $("stock").onclick=edit(()=>{
    $("code").value=scripts[s.page]=source(s.page);
    apply(false);
  });
  $("break").onclick=edit(()=>{
    if(s.panic){$("notice").textContent="Resume Atlas first.";return;}
    m._selectPage(1);
    install(1,1,source(2));
    midi(1,176,49,1);
    $("code").value=scripts[1];
    $("notice").textContent="Space exceeded 512 instructions. Its K2 edit was discarded. Turn K2 on the stock map or enable your Space draft.";
  });
  function next() {
    if(mode!=="walk") {manual();fresh();mode="walk";}
    if(action===11) {manual();paint();return;}
    action++;
    if(!m._guide(action)) throw Error("Guide failed");
    LabSound.stop();
    advance(150,0);
    pressed=action<6;
    $("tip").textContent=walk[action];
    $("notice").textContent=action===5||action===9?"Space stopped at the instruction limit. Voice kept its private Lua state.":
      action>=4&&action<11?"The active page’s K2 mode is shown above. The other page keeps its own binding.":"The mappings are active without any Lua job.";
    if(action===11){ running=false; clock=performance.now(); }
    due=performance.now()+1650;
    paint();
  }
  $("auto").onclick=()=>{
    if(mode!=="walk"||action===11){manual();next();running=true;}
    else {running=!running;due=performance.now()+1650;if(!running) LabSound.stop();}
    paint();
  };
  $("next").onclick=()=>{running=false;next();};
  $("compare").onclick=()=>{
    manual();fresh(Number($("profile").value));mode="pass";
    $("tip").textContent="Replaying both pages, six held keys and the external controller.";
    $("compareResult").textContent="Replaying…";
    paint();
  };
  fresh();
  paint();
  function cycle() {
    const t=performance.now();
    if(mode==="walk"&&action<11){
      if(running&&t>=due) next();
    } else {
      const blocks=Math.min(75,Math.floor((t-clock)*.75));
      if(blocks>0) {
        const n=mode==="pass"?Math.min(blocks,3600-s.block):blocks;
        if (s.panic) m._advance(n,0);
        else advance(n,mode==="pass"?1:0);
        clock=blocks===75?t:clock+n/.75;
        paint();
        if(mode==="pass"&&s.block===3600){
          const ok=s.hash==="739dbc3c"&&s.nonzero===3600&&s.switches===12&&!s.keys;
          manual();
          $("compareResult").textContent=(ok?"Match":"Mismatch")+" · "+s.hash+" · "+s.calls+" callbacks · "+s.switches+" switches";
          $("notice").textContent="Replay complete. Both pages are ready for manual control.";
          paint();
        }
      }
    }
    requestAnimationFrame(cycle);
  }
  requestAnimationFrame(cycle);
}
start().catch(e=>{$("transport").textContent="Setup failed";$("tip").textContent=e.message;});
