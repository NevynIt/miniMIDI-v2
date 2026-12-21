function rotationReplay(data, compressed, archive) {
  const $ = id => document.getElementById("rot-" + id);
  const names = {
    g0:"No guard",g8:"8-bit guard",g16:"16-bit guard",g32:"32-bit guard",
    invert:"32 bits · low sentinel",toggle:"32 bits · alternating",
    missed:"Missed sync",interval:"Number every fourth frame",exact:"Number every frame",
    aligned:"Aligned handoff",novote:"Missing vote",lost:"Lost commit",
    missing:"Missing number",repeat:"Repeated number",invalid:"Damaged number",
    starve:"DMA starvation",low:"Clock held low",high:"Clock held high"
  };
  const labels = {
    aligned:"The follower passes the first 32 bits to its number comparator before driving the assigned payload.",
    lost:"The final commit is withheld. Both old word assignments expire at frame 32768.",
    novote:"One positive vote is absent. Neither new word is granted.",
    exact:"The late follower compares its expected number with the next frame and parks.",
    missed:"The follower missed the first frame marker. Its queue is one frame behind at bit 133.",
    interval:"The periodic number comes too late to stop the follower at the handoff.",
    starve:"The follower runs out of data after bit 87 of frame 32768. Its next eight bits and nine later words are missing.",
    missing:"The first number of the new map is absent. Later good frames cannot restart the spent grant.",
    invalid:"One session bit is flipped. The follower stops with queued data remaining.",
    repeat:"The counter repeats the preceding frame. The follower parks before the payload.",
    low:"A stops the clock low at bit 128. The clock monitor parks both queues.",
    high:"A stops the clock high at bit 128. The clock monitor parks both queues."
  };
  const shots=data.shots.filter(r=>compressed[r.id]);
  let pair="AB", mode="g8", trial, samples, boundary, centre, span=80, serial=0;
  const bytes=text=>Uint8Array.from(atob(text),c=>c.charCodeAt(0));
  const buttons=id=>[...$(id).querySelectorAll("button")];
  const set=(el,text)=>el.textContent=text;
  const line=(n,value)=>n+" · "+value;
  const ns=n=>n.toFixed(1)+" ns";
  function buildName(r) {
    const name={pilot:"Pilot",initial:"Initial",later:"Later input sample",revised:"Revised"}[r.build];
    let detail=r.loaded?" · DMA load":" · normal";
    if (r.interrupt) detail=" · "+r.interrupt.kind+" "+r.interrupt.board;
    else if(r.id.startsWith("interrupt")) detail=" · rejoin";
    else if(r.id.startsWith("repair") || r.id.startsWith("early")) detail=" · repeat";
    if(Object.keys(r.anomalies).length) detail+=" · mismatch";
    return name+detail+" · "+r.cmd;
  }
  const preview = sound.preview($("local"), 'pin levels', 'Listen to the two data lines in the visible window. Each beat covers one sixteenth of the plot. A pin that spends more time high plays a louder upper octave.', () => {
    const notes = [];
    const start = windowStart();
    for (let i=0; i<16; i++) {
      const left = start + Math.floor(span*i/16), right = start + Math.floor(span*(i+1)/16);
      for (const board of pair) {
        const mask = 1 << "ABC".indexOf(board);
        let high = 0;
        for (let t=left; t<right; t++) if (samples[t] & mask) high++;
        const fraction = high / (right - left);
        notes.push([i*.14, voice(board), .14, .1 * (1-fraction)],
                   [i*.14, voice(board)+12, .14, .13 * fraction]);
      }
    }
    return sound.notes(notes);
  });
  const windowStart = () => Math.max(0,Math.min(samples.length-span,centre-Math.floor(span/2)));
  function draw() {
    if(!samples) return;
    const a=windowStart(), b=a+span;
    const X=i=>(i-a)*840/span;
    const pins=[...pair].map(c=>"ABC".indexOf(c)).concat([4,5]);
    const colors=["#b4a1f9","#87d8fa","#f3c477",null,"#deeee9","#deeee9"];
    $("pins").replaceChildren();
    let svg="";
    for(let i=0;i<10;i++) svg+='<path stroke="#20312a" d="M'+i*84+' 0V192"/>';
    const color=boundary?.kind==="gap"?"#cafa81":boundary?.kind==="overlap"?"#ff997e":"#ffcf88";
    if(boundary?.ticks!=null) {
      const first=Math.min(boundary.on,boundary.off);
      svg+='<rect fill="'+color+'" opacity=".22" x="'+X(first)+'" width="'+
        Math.max(1,Math.abs(boundary.ticks)*840/span)+'" height="96"/>';
    }
    const marks=boundary ? boundary.changes || [boundary.off,boundary.on] : [trial.focus];
    for(const i of marks) if(i>=a && i<b)
      svg+='<path stroke="'+color+'" opacity=".8" d="M'+X(i)+' 0V192"/>';
    pins.forEach((pin,k)=>{
      const label=document.createElement("span");
      set(label,line([...pair,"CLK","FS"][k],"GP"+(4+pin)));
      label.style.color=colors[pin];
      $("pins").append(label);
      const high=i=>samples[i] & (1<<pin);
      const y=i=>48*k+(high(i)?11:37);
      let path="M0 "+y(a);
      for(let i=a+1;i<b;i++) if(high(i)!==high(i-1)) path+="H"+X(i)+"V"+y(i);
      svg+='<path stroke="'+colors[pin]+'" d="'+path+'H840"/>';
    });
    $("lines").innerHTML=svg;
    $("pan").value=centre;
    set($("start"),"Sample "+a);
    set($("end"),"Sample "+(b-1));
    set($("span"),(span/120).toFixed(3)+" µs in view");
    buttons("zooms").forEach(el=>el.setAttribute("aria-pressed",+el.dataset.span===span));
  }
  function event() {
    if(!samples) return;
    const r=trial, e=boundary=r.edges[+$("event").value];
    $("read").dataset.kind=e?.kind || (r.local_multi?"overlap":"gap");
    if(e) {
      const direction=e.direction.split("").join(" → ");
      const what=e.kind==="gap"?"Level gap":e.kind==="overlap"?"Level overlap":"Inconclusive";
      set($("read"),direction+" · "+what+(e.ticks==null?"":" · "+ns(Math.abs(e.ns))));
      const guard=({g0:0,g8:8,g16:16})[mode]??32;
      const detail=e.reason ? (e.reason==="extra transition"?
        "The level crossed the threshold more than once. A unique gap cannot be measured.":"No unique edge pair was visible.") :
        "New crossing minus old crossing spans "+ns(e.bounds_ns[0])+" to "+ns(e.bounds_ns[1])+" with one sample allowed per edge.";
      set($("detail"),"Frame "+e.frame+", bit "+e.bit+". "+detail+" Two guards leave "+(256-2*guard)+" test bits per frame.");
      centre=e.ticks==null?e.sample+10:Math.round((e.on+e.off)/2);
      span=e.ticks==null?80:Math.abs(e.ticks)<120?160:480;
    } else if(r.compare) {
      const {frame,bit,expected,actual,next}=r.compare;
      set($("read"),"Frame "+frame+" · bit "+bit+" · "+(actual||"neither")+" enabled");
      $("read").dataset.kind=expected===actual?"gap":"overlap";
      set($("detail"),"The queue calls for "+(expected||"no writer")+". At bit "+(bit+1)+
        " the enable record shows "+(next||"no writer")+". The vertical line marks the first sample under inspection.");
      centre=r.focus;
      span=80;
    } else {
      const mark=r.bit133;
      const c=mark?.oe;
      let title=mark?"Bit 133 · "+(c?c.split("").join(" and ")+" enabled":"neither enabled"):"Clock stopped · bit 128";
      if(mode==="starve") title="DMA exhausted · bit 88";
      set($("read"),title);
      const bits=mark && mode!=="starve" ? " Frame 32768, bit 133 reads "+pair.split("").map(b=>b+" = "+mark.pins[b]).join(", ")+".":"";
      set($("detail"),labels[mode]+bits);
      centre=r.focus;
      span=80;
    }
    const issue=Object.entries(r.anomalies).map(([b,v])=>b+" disagrees with its queue at "+v.oe+
      " enable positions and "+v.level+" driven samples.").join(" ");
    const fault=r.interrupt ? (r.interrupt.kind==="halt"?" CPU "+r.interrupt.board+" halted during capture.":
      " Watchdog reset on "+r.interrupt.board+" after the clock stop."):"";
    set($("local"),"Local enables · "+r.local_multi+" of "+r.scored+" bit positions had two writers. "+
      (r.relative_hz?(r.relative_hz/1e6).toFixed(4)+" MS/s relative to FS.":"Rate unavailable during the stall.")+
      fault+" "+issue);
    draw();
  }
  async function load(target) {
    const ticket=++serial;
    sound.stop(preview);
    preview.disabled=true;
    samples=null;
    const r=trial=shots.find(r=>r.id===$("shot").value);
    set($("observer"),r.observer+" watches · "+pair[0]+(r.edges.length?" first":" sends numbers"));
    $("event").replaceChildren();
    r.edges.forEach((e,i)=>$("event").add(new Option(e.direction.split("").join(" → ")+" · "+e.frame+" / "+e.bit,i)));
    if(!r.edges.length) {
      const position=r.compare?"Frame "+r.compare.frame+" / "+r.compare.bit:
         r.bit133?(mode==="starve"?"Frame 32768 / 88":"Frame 32768 / 133"):"Clock stop";
      $("event").add(new Option(position,"0"));
    }
    $("event").disabled=!r.edges.length;
    const unclear=r.edges.findIndex(e=>e.kind==="unresolved");
    const position=target?.record ? r.edges.findIndex(e=>e.frame===target.frame && e.bit===target.bit) : unclear;
    $("event").selectedIndex=Math.max(0,position);
    try {
      const stream=new Blob([bytes(compressed[r.id])]).stream().pipeThrough(new DecompressionStream("gzip"));
      const trace=new Uint8Array(await new Response(stream).arrayBuffer());
      if(ticket!==serial) return;
      if(trace.length!==32000) throw Error("Length");
      samples=trace;
      preview.disabled=false;
      event();
      $("lines").dataset.shot=r.id;
    } catch (error) {
      if(ticket!==serial) return;
      $("lines").replaceChildren();
      set($("read"),"Cannot unpack this capture. Download the raw traces below.");
      set($("detail"),"This viewer requires a browser with gzip decompression.");
      set($("local"),"");
    }
  }
  function choose(test,target) {
    const before=trial;
    mode=test;
    $("test").value=mode;
    buttons("modes").forEach(el=>el.setAttribute("aria-pressed",el.dataset.rot===mode));
    buttons("pairs").forEach(el=>el.setAttribute("aria-pressed",el.dataset.pair===pair));
    const list=shots.filter(r=>r.mode===mode && r.pair===pair)
      .sort((a,b)=>rank(a)-rank(b));
    function rank(r) {
      return (r.build==="revised"?0:10)+(r.interrupt||r.id.startsWith("interrupt")?4:0)+
        (r.loaded?1:0)+(r.id.startsWith("repair")?2:0);
    }
    $("shot").replaceChildren();
    list.forEach(r=>$("shot").add(new Option(buildName(r),r.id)));
    if(before && before.loaded && list.some(r=>r.loaded)) $("shot").value=list.find(r=>r.loaded).id;
    if(target) $("shot").value=target.record;
    load(target);
  }
  for(const key of ["AB","BA","AC","CA","BC","CB"]) {
    const el=document.createElement("button");
    set(el,key.split("").join(" / "));
    el.dataset.pair=key;
    el.onclick=()=>{pair=key;choose(mode)};
    $("pairs").append(el);
  }
  buttons("modes").forEach(el=>el.onclick=()=>choose(el.dataset.rot));
  buttons("zooms").forEach(el=>el.onclick=()=>{span=+el.dataset.span;draw()});
  Object.entries(names).forEach(([key,name])=>$("test").add(new Option(name,key)));
  $("test").onchange=()=>choose($("test").value);
  $("shot").onchange=load;
  $("event").onchange=event;
  $("home").onclick=event;
  for(const [key,record] of [["old","base-sync-reverse/71BC09aligned"],["new","repair/71BC09aligned"]]) {
    $(key).disabled=!compressed[record];
    $(key).onclick=()=>{
      pair="CA";
      choose("aligned",{record});
      $("observer").scrollIntoView({block:"start"});
    };
  }
  $("pan").oninput=()=>{centre=+$("pan").value;draw()};
  const table=$("summary");
  const headings=["g0","g8","g16","g32","invert","toggle"];
  const title=table.insertRow();
  for(const h of ["Pins","0 bits","8 bits","16 bits","32 bits","Low","Alternating"]) {
    const th=document.createElement("th");
    set(th,h); title.append(th);
  }
  for(const key of ["AB","BA","AC","CA","BC","CB"]) {
    const row=table.insertRow();
    const label=document.createElement("th");
    set(label,key.split("").join(" → ")); row.append(label);
    for(const test of headings) {
      const item=data.directions[test]?.[key], cell=row.insertCell();
      if(!item) continue;
      const el=document.createElement("button");
      set(el,item.minimum_ns==null?"—":ns(item.minimum_ns));
      cell.dataset.neg=item.minimum_ns<0;
      el.title=item.bounds_ns?item.bounds_ns.map(ns).join(" to "):item.unresolved+" ambiguous transitions";
      el.setAttribute("aria-label",key.split("").join(" to ")+", "+names[test]+", "+el.title);
      el.onclick=()=>{
        pair=shots.find(r=>r.id===item.record).pair;
        choose(test,item);
        $("event").focus({preventScroll:true});
        $("observer").scrollIntoView({block:"start"});
      };
      cell.append(el);
    }
  }
  const stat=data.summary.revised;
  set($("budget"),"Low and alternating use 32-bit guards. A 16-bit guard at each transition leaves 224 of 256 bits. Two 32-bit guards leave 192. A separate 32-bit frame number would cost another 12.5% of the lane.");
  set($("quality"),stat.shots+" captures with the revised firmware. "+stat.samples.toLocaleString("en-US")+
    " accepted observer samples. Rates against nominal 48 kHz frame sync ranged from "+
    stat.rates.map(v=>(v/1e6).toFixed(4)).join(" to ")+" MS/s. A shares its oscillator with the clock generator. "+
    stat.rejected.length+" rejected revised captures. No missing samples detected in accepted traces. "+
    "The checks cover transfer length, write position, FIFO stalls, clock edges and timing. A single missing tick can hide inside jitter.");
  function save(blob,name) {
    const a=document.createElement("a");
    a.href=URL.createObjectURL(blob);
    a.download=name; a.click();
    setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  }
  $("capture").onclick=()=>save(new Blob([bytes(archive)]),"R72-rotations.tar.xz");
  $("save").onclick=()=>save(new Blob([JSON.stringify(data)],{type:"application/json"}),"R72-measurements.json");
  choose(mode);
}
