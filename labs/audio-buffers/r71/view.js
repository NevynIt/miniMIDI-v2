function scopeReplay(record) {
  const $ = id => document.getElementById("scope-" + id);
  const boards = "ABC", colors = ["#b4a1f9","#87d8fa","#f3c477"];
  const roles = [...$("roles").querySelectorAll("button")];
  const modes = [...$("modes").querySelectorAll("button")];
  let observer = "C", ticks = "4";
  function display() {
    roles.forEach(b => b.setAttribute("aria-pressed",b.dataset.observer===observer));
    modes.forEach(b => b.setAttribute("aria-pressed",b.dataset.ticks===ticks));
    const {samples, row, origin} = record.vectors[observer][ticks];
    const pins = [...row.direction].map(b=>boards.indexOf(b)).concat([4,5]);
    const labels = [...row.direction,"CLK","FS"];
    const mark = row.kind==="overlap" ? "#ff917a" : row.kind==="gap" ? "#cafa81" : "#f3c477";
    let paths = '<rect y="0" height="82" fill="'+mark+'" opacity=".22" x="'+
      (Math.min(row.off,row.on)-origin)*10+'" width="'+Math.max(1,Math.abs(row.ticks)*10)+'"/>';
    for(let i=0;i<50;i++) paths+='<path stroke="#273630" style="stroke-width:1" d="M'+i*10+' 0V164"/>';
    $("pins").replaceChildren();
    pins.forEach((pin,k)=>{
      const label = document.createElement("span");
      label.textContent=labels[k]+" · GP"+(4+pin);
      label.style.color=colors[pin]||"#c9d6d1";
      $("pins").append(label);
      let path="";
      samples.forEach((v,j)=>{
        const h=41*k+(v&(1<<pin)?9:32);
        path+=(j===0?"M0 ":"V")+h+"H"+(j+1)*10;
      });
      paths+='<path stroke="'+label.style.color+'" d="'+path+'"/>';
    });
    $("lines").innerHTML=paths;
    $("label").dataset.kind=row.kind;
    const outcome=row.kind==="unresolved"?"Inconclusive": row.kind==="gap"?"Level gap":"Level overlap";
    $("label").textContent=outcome+" · "+Math.abs(row.ns).toFixed(1)+" ns";
    $("text").textContent="Observer "+observer+" sees "+row.direction[0]+" fall and "+row.direction[1]+
      " rise. Allowing one tick per edge gives "+row.bounds_ns[0].toFixed(1)+" to "+row.bounds_ns[1].toFixed(1)+
      " ns. "+(row.kind==="unresolved"?"The order is unresolved.":"These are pin levels. Either driver could already be off.");
  }
  roles.forEach(b=>b.onclick=()=>{observer=b.dataset.observer;display();});
  modes.forEach(b=>b.onclick=()=>{ticks=b.dataset.ticks;display();});
  sound.preview($("text"), 'edges', 'The two pitches follow the selected pins. Each of the 50 synthetic samples lasts 40 ms here. Listen for a gap or both notes together.', () => {
    const {row,origin,samples} = record.vectors[observer][ticks];
    return sound.notes([
      [0, voice(row.direction[0]), (row.off - origin)*.04],
      [(row.on - origin)*.04, voice(row.direction[1]), (samples.length + origin - row.on)*.04]
    ]);
  });
  const old=record.replays["R38 missed"], exact=record.replays["R67 faults3 perframe"];
  $("archive").textContent="In the R38 slip, the senders enabled "+old.multi+
    " of the same bit positions. All three receivers saw opposing values in "+old.opposed+
    ". R67’s exact-frame check gave "+exact.multi+" shared positions. These records cannot time the edges together.";
  $("invalid").textContent="The decoder rejected "+Object.keys(record.faults).length+
    " damaged synthetic cases and seven archived traces with missing clock edges. A stalled FIFO can spoil timing even with the expected byte count.";
  $("save").onclick=()=>{
    const a=document.createElement("a");
    a.href=URL.createObjectURL(new Blob([JSON.stringify(record)],{type:"application/json"}));
    a.download="R71-offline.json";
    a.click();
    setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  };
  display();
}
