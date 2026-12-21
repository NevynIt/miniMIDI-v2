"use strict";
const $=id=>document.getElementById(id);
const fmt=x=>Number(x).toLocaleString("en-US");
const cases=["Clean switch","Backing muted","Studio takeover","Same frame","Bad insert","Retry","Late packets"];
const label=["Snapshot","Macro"];
const link=g=>g&1?"TDM":"USB";
const keys=g=>["muted","Main","Cue","Main + Cue"][(g>>1)&3];
const held=g=>["Released","PC 1 held","PC 2 held","Both C4s held"][g];
const graphLabel=g=>`${link(g)} · ${keys(g)} · backing ${g&8?"on":"off"}`;
const route=r=>`r${r.revision} · ${graphLabel(r.graph)}`;
const active=v=>v?"on":"";
function decode(text){
  if(!text) throw Error("The applied routes did not match the requested patch.");
  const [header,...lines]=text.split("\n");
  const fields=header.split(",");
  return new Map(lines.map(line=>{
    const row={};
    line.split(",").forEach((value,i)=>row[fields[i]]=/^\d+$/.test(value)?Number(value):value);
    return [row.slot,row];
  }));
}
function graph(r){
  const g=r.graph,main=g&2,cue=g&4,bed=g&8;
  const wire=(d,on)=>`<path d="${d}" class="${active(on)}"/>`;
  const block=(x,y,w,name,on)=>`
    <rect x="${x}" y="${y}" rx="9" width="${w}" height="38" class="${active(on)}"/>
    <text x="${x+w/2}" y="${y+24}" class="${active(on)}">${name}</text>`;
  const meter=(y,value)=>`<rect class="meter" x="373" y="${y}" width="${Math.min(96,value*96/8192)}" height="4" rx="2"/>`;
  return `<svg viewBox="0 0 488 183" role="img" aria-label="${route(r)}, ${held(r.gates)}">
    ${wire("M109 35 H148 Q161 35 161 48 V51 Q161 60 174 60 H192",1)}
    ${wire("M109 101 H148 Q161 101 161 88 V83 Q161 74 174 74 H192",1)}
    ${wire("M109 151 H338 Q352 151 352 135 Q352 121 366 121 H373",bed)}
    ${wire("M296 61 H310 Q322 61 322 49 V48 Q322 36 334 36 H373",cue)}
    ${wire("M296 76 H309 Q322 76 322 88 V94 Q322 106 334 106 H373",main)}
    ${block(13,16,96,"PC 1  ·  C4",r.gates&1)}
    ${block(13,82,96,"PC 2  ·  C4",r.gates&2)}
    ${block(13,132,96,"Backing",bed)}
    <text x="146" y="24" class="captionText">${link(g)}</text>
    <text x="146" y="119" class="captionText">TDM</text>
    ${block(192,49,104,"Piano C",r.gates)}
    <text x="244" y="108" class="captionText">${link(g)} return</text>
    <text x="244" y="126" class="captionText">×${g&1?2:1} / ÷${g&1?2:1}</text>
    ${block(373,17,101,"Cue",cue)}
    ${meter(61,r.cue_peak)}
    ${block(373,96,101,"Main",main||bed)}
    ${meter(140,r.main_peak)}
    <text x="422" y="163" class="captionText">PCM peak</text>
  </svg>`;
}
function eventName(a,b){
  const list=[];
  if(a.slot===2160) list.push("Two C4 attacks");
  if(a.press||b.press) list.push(a.slot===2197?"Pad press":"Retry");
  if(!a.press&&!b.press&&[a,b].some(r=>r.pad_result!=="idle")) list.push("Pad edit");
  if([a,b].some(r=>r.pad_result==="rejected")) list.push("Rejected");
  if(a.studio_result!=="idle") list.push("Studio edit");
  if(a.reply==="lost") list.push("Reply lost");
  if(a.reply==="read") list.push("Readback");
  if(a.slot===2210) list.push("PC 1 releases");
  else if(a.slot===2240) list.push("PC 2 releases");
  else if(a.routed&&a.slot!==2160) list.push("Late packet");
  if(a.slot===2241) list.push("Release tail clear");
  return list.join(" · ");
}
function describe(a,b,example,scenario){
  const t=a.slot;
  if(t<2160) return ["Ready to play","The backing track is already running."];
  if(a.reply==="lost") return ["Studio missed its reply","The graphs show the applied routes. The Studio lines show the last confirmed settings. Step forward to read again without resending the edit."];
  if(a.reply==="read") return ["Readback caught up","Studio fetched the applied settings once. A missing reply did not trigger a retry."];
  if(t<2197) return ["Two players hold C4","The two C4s share one piano. Each source owns its own release."];
  if(t===2210) return ["PC 1 sends its release","A velocity-zero Note On arrives through the current link. PC 2 still owns its C4."];
  if(t>=2240) return ["Both C4s released",`${a.graph===b.graph?"The patches agree.":"Different patches remain."} Each run delivered two attacks and two releases. ${t===2241?"The keys are silent now.":"The release tail clears in one block."}`];
  if([a,b].some(r=>r.pad_result==="rejected"))
    return ["Patchbay rejected the insert","A MIDI insert was placed on an audio return. The failed edit changes no routes. Earlier macro moves remain in effect."];
  if(example&&scenario===2&&t>=2205)
    return ["Two notes held, no key output on the macro","Studio sent the keys to Cue alone. The last macro move closed Cue. The snapshot had already finished, so Studio kept its Cue route there."];
  if(example&&scenario===3&&t>=2201)
    return ["Studio wins the shared frame","The macro requested TDM and Studio requested USB in the same block. Only USB reached the instrument. The snapshot had already run on TDM."];
  if(example&&scenario===1)
    return ["The snapshot restores the backing","The macro only touched Cue and the link. Studio’s earlier backing mute survives on the right."];
  if(example&&scenario===5&&t>=2203)
    return ["A fresh press starts the repair","The bad insert is gone. Each pad runs again from the last applied patch. An already-open Cue needs no new revision."];
  if(scenario===6&&t>=2199)
    return ["Only current releases count",`The snapshot ignored ${a.stale} stale and ${a.duplicates} duplicate packets. The macro ignored ${b.stale} stale and ${b.duplicates} duplicates. Neither replay retriggers C4.`];
  if(example&&scenario===0)
    return t<2205?["Only the macro opens Cue","The snapshot moves to TDM at once. The macro opens Cue, moves the link, then closes Cue 256 frames after the pad press."]:["Same patch, different history","The final Main signal matches. The brief Cue send existed only on the macro. One publication versus three."];
  return [eventName(a,b)||"Between edits",a.graph===b.graph?"Both graphs agree at this frame.":"The two graphs differ at this frame."];
}

async function start(){
  const m=await PatchRecall({noInitialRun:true});
  const script=m.cwrap("script","string",["number"]);
  const bind=m.cwrap("bindPads","string",["string","string"]);
  const replay=m.cwrap("runPad","string",Array(6).fill("number"));
  const editors=[$("snapshot"),$("macro")];
  let frames,events,example=true,scenario=0,args=[0,0,2199,0],slot=2197,timer=0;
  let edits=0,original;
  const peerHint=$("reply").textContent;
  const cards=label.map((name,i)=>{
    const card=document.createElement("article");
    card.id=`pad${i+24}`;
    card.innerHTML=`<div class="top">
      <button class="pad" aria-label="Press pad ${i+24}, ${name}">
        <b>${i+24}</b><span><span class="kind">Press pad</span><span class="padname">${name}</span></span>
      </button><span class="rev"></span>
    </div>
    <div class="graph"></div>
    <div class="status"><span class="signal"></span><span class="owners"></span></div>
    <div class="last"></div>`;
    card.querySelector("button").onclick=()=>{
      pause();
      frames[i]=decode(replay(i,scenario,...args));
      show(2197,i);
      card.animate([{transform:"scale(.99)"},{transform:"scale(1)"}],{duration:160});
    };
    $("pair").append(card);
    return card;
  });
  const buttons=cases.map((text,i)=>{
    const b=document.createElement("button");
    b.textContent=text;
    b.onclick=()=>load(i);
    $("cases").append(b);
    return b;
  });
  // Stretch the event timeline, not the sampling rate. Use the actual backing
  // as a percussive loop and hold each source's C4 only on its applied buses.
  const at=m._backing()>>1;
  const bed=Float32Array.from(m.HEAP16.subarray(at,at+4096),
      (x,i)=>x/32768*Math.min(1,i/96,(4095-i)/160));
  const pulse=new Float32Array(48000);
  for(let i=0;i<4;i++) pulse.set(bed,i*12000);
  const silence=new Float32Array(pulse.length);
  function listen(rows,only){
    if(!LabSound.enabled) return;
    LabSound.stop();
    const backing=rows.map((r,i)=>{
      if(only!==undefined&&only!==i) return silence;
      const pan=i?1:-1;
      const level=((r.gates&1)+(r.gates>>1&1))*35;
      if(r.graph&2) LabSound.note(60,level,1.22,0,pan);
      if(r.graph&4) LabSound.note(60,level,1.22,0,pan,true);
      return r.graph&8?pulse:silence;
    });
    if(backing.includes(pulse)) LabSound.clip(...backing);
  }
  $("raw").onclick=()=>{
    pause();
    if(!LabSound.enabled){$("explain").textContent="Choose Enable sound first, then play the render.";return;}
    const clips=[0,1].map(pad=>{
      const main=m._channel(pad,0)>>2, cue=m._channel(pad,1)>>2;
      return Float32Array.from(m.HEAPF32.subarray(main,main+4096),(x,i)=>x+m.HEAPF32[cue+i]);
    });
    LabSound.clip(...clips);
  };
  function pause(){
    LabSound.stop();
    clearInterval(timer);timer=0;
    $("play").textContent="Play both";
  }
  function show(t,only){
    slot=t;
    $("scrub").value=t;
    const [a,b]=frames.map(rows=>rows.get(t));
    listen([a,b],only);
    $("clock").textContent=`Frame ${fmt(a.frame)} · Block ${fmt(t)}`;
    $("back").disabled=t<=2160;
    $("next").disabled=t>=events.at(-1);
    $("events").querySelectorAll("tr").forEach(el=>el.classList.toggle("selected",Number(el.dataset.slot)===t));
    [a,b].forEach((r,i)=>{
      const el=q=>cards[i].querySelector("."+q);
      el("rev").textContent=`Revision ${r.revision}`;
      el("graph").innerHTML=graph(r);
      el("signal").textContent=`Keys → ${keys(r.graph)} · Backing ${r.graph&8?"on":"off"}`;
      el("owners").textContent=held(r.gates);
      const rejected=r.pad_result==="rejected";
      const lost=r.reply==="lost";
      const info=lost?"Lost reply · last seen":r.reply==="read"?"Read again":"Studio";
      el("last").classList.toggle("warn",lost||rejected);
      el("last").textContent=`${rejected?"Edit rejected · ":""}${info} r${r.peer_rev} · ${graphLabel(r.peer)}`;
    });
    const [title,story]=describe(a,b,example,scenario);
    $("story").textContent=title;
    $("explain").textContent=story;
    $("repair").hidden=scenario!==4||!frames.some(f=>f.get(2271).rejected);
  }
  function load(index){
    pause();scenario=index;
    if(index!==7) $("reply").textContent=peerHint;
    frames=[0,1].map(p=>decode(replay(p,index,...args)));
    events=[];
    $("events").replaceChildren();
    for(let i=2160;i<2272;i++){
      const [a,b]=frames.map(f=>f.get(i));
      const text=eventName(a,b);
      if(!text) continue;
      events.push(i);
      const tr=$("events").insertRow();
      tr.dataset.slot=i;
      const btn=document.createElement("button");
      btn.textContent=fmt(a.frame);
      btn.onclick=()=>{pause();show(i);};
      tr.insertCell().append(btn);
      for(const field of [text,route(a),route(b),held(a.gates)]) tr.insertCell().textContent=field;
    }
    buttons.forEach((b,i)=>b.setAttribute("aria-pressed",i===index));
    $("scrub").max=events.at(-1);
    const failed=events.find(i=>frames[1].get(i).pad_result==="rejected")||2197;
    const retry=events.find(i=>i>2197&&frames[1].get(i).press)||2203;
    show([2197,2197,2199,2201,failed,retry,2204,args[2]][index]);
  }
  function step(){
    const next=events.find(i=>i>slot);
    if(next) show(next);
    if(slot>=events.at(-1)) {clearInterval(timer);timer=0;$("play").textContent="Play both";}
  }
  $("play").onclick=()=>{
    if(timer){pause();$("play").textContent="Continue";return;}
    show(slot>=events.at(-1)||$("play").textContent!=="Continue"?2160:slot);
    $("play").textContent="Pause";
    timer=setInterval(step,1430);
  };
  $("back").onclick=()=>{pause();show(events.filter(i=>i<slot).pop()||2160);};
  $("next").onclick=()=>{pause();step();};
  $("repair").onclick=()=>load(5);
  $("scrub").oninput=e=>{pause();show(Number(e.target.value));};
  document.querySelectorAll("[data-t]").forEach(b=>b.onclick=()=>{pause();show(Number(b.dataset.t));});
  $("send").onclick=()=>{
    const [mask,value]=$("request").value.split(",").map(Number);
    const t=Number($("where").value);
    args=[mask,value,t,$("lose").checked?2:0];
    load(7);
    const [a,b]=frames.map(f=>f.get(t));
    $("reply").textContent=`At frame ${fmt(t*32)} the snapshot run shows ${route(a)} and the macro run shows ${route(b)}.`+
       ($("lose").checked?` Read again at frame ${fmt((t+1)*32)}.`:"");
  };
  function draft(graph){
    if(graph<0) throw Error("The new route could not be recorded.");
    $("link").textContent="Link · "+link(graph);
    for(const b of document.querySelectorAll("[data-field]")){
      b.setAttribute("aria-pressed",!!(graph&Number(b.dataset.field)));
      b.disabled=edits===8;
    }
    $("message").classList.remove("warn");
    $("counter").textContent=`${edits} / 8 moves`;
    editors.forEach((e,i)=>e.value=script(i));
    $("message").textContent="Draft updated. Bind it to change the pads.";
  }
  function install(){
    pause();
    const text=editors.map(e=>e.value);
    const error=text.some(t=>new TextEncoder().encode(t).length>2048)?"Each script has a 2,048 byte limit.":bind(...text);
    $("message").classList.toggle("warn",!!error);
    if(error){
      $("message").textContent=`Could not load both pads. ${error} The previous bindings still work.`;
      return;
    }
    example=text.every((s,i)=>s===original[i]);
    load(0);
    $("memory").textContent=`Lua after load · ${m._heldLua()} B`;
    $("message").textContent=`Both pads are ready. Loader peak ${fmt(m._peakLua())} B in WebAssembly.`;
  }
  function reset(){
    const learned=m._example();
    if(!learned) throw Error("Could not load the example.");
    original=[script(0),script(1)];
    edits=3;
    draft(learned);
    install();
  }
  $("restore").onclick=reset;
  $("new").onclick=()=>{edits=0;draft(m._startTake());};
  document.querySelectorAll("[data-field]").forEach(b=>b.onclick=()=>{
    edits++;
    draft(m._change(Number(b.dataset.field)));
  });
  editors.forEach(e=>e.oninput=()=>{$("message").textContent="Draft changed. Bind to apply it.";});
  $("bind").onclick=install;
  reset();
  $("desk").disabled=false;
  if(location.hash==="#learn") $("learn").open=true;
}
document.querySelector('a[href="#learn"]').onclick=()=>{$("learn").open=true;};
start().catch(e=>{$("story").textContent="Setup failed";$("explain").textContent=e.message;});
