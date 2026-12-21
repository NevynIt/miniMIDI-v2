function gateReplay(cases, results, compressed) {
  const $ = id => document.getElementById("gate-" + id);
  const boards = ["A", "B", "C"];
  const colors = ["#b4a1f9", "#87d8fa", "#f3c477"];
  const texts = {
    missed: ["R38 · B one frame late", "B used its previous mask. At the handover, it drove the same positions as A. The original 43 scored frames include seven map changes."],
    interval: ["Number every fourth frame", "B missed the first marker after training. The next numbered check arrived one frame after the switch. It caught the slip too late."],
    periodic: ["Repeated group number", "Sending the same number four times failed too. B mistook its previous frame for a current one."],
    perframe: ["Check every frame", "B expected 32766 and read 32767. Its output stayed off despite a valid commit and queued data. A and C kept their turns."],
    recover: ["Fresh grant", "A new numbered exchange and three matching votes admitted B again. Scrub back one frame to see B hand word 4 to A."],
    normal: ["Aligned start", "B and A exchange words 4 and 2. C keeps word 6. The dark gaps leave time for each output to release, including at the frame boundary."],
    join: ["Late receiver", "B started listening one frame late during training. It identified frames 32655 and 32656, then voted for the correct switch."],
    base: ["Dedicated control", "The three separate wires stay driven, including when a board sends zero. Combining these outputs would create contention."],
    noA: ["No A vote", "A skipped its own vote. Even the clock owner must acknowledge."],
    noB: ["No B vote", "Without the outgoing writer’s vote, A cannot take word 4. The old permission expires anyway."],
    noC: ["No C vote", "C kept the same position but its lease changes too. Two votes do not admit the new map."],
    delay: ["Late B vote", "B replied eight frames after the decision. The expired vote could not revive the switch."],
    old: ["Old version", "B acknowledged version 1. The proposal required version 2."],
    wrong: ["Wrong switch frame", "B voted for 32769. The proposed switch was 32768."],
    lost: ["Final commit lost", "All three voted. A withheld the commit. The old map expired, leaving every payload position quiet while A kept sending numbers."],
    loseA: ["A misses the commit", "Word 4 stays quiet. A continues to supply sync. B’s dry audio and C’s return survive."],
    loseB: ["B misses the commit", "The outgoing writer releases word 4 even though it missed the commit. B’s new dry position stays quiet and C’s echo continues."],
    loseC: ["C misses the commit", "A and B change places. C’s return is missing for ten observed frames."],
    post: ["Sync lost after ACK", "B discarded the frame after its vote. Its earlier vote could not authorize it to play after losing alignment."],
    missing: ["Missing number", "The sync word is absent at the switch. Later good numbers alone cannot restart a spent grant."],
    repeat: ["Stale number", "A repeated 32767 at the switch. Both followers stopped before the first payload."],
    invalid: ["Damaged number", "One bit of the session identifier changed. Both followers discarded the remaining queue."],
    starve: ["DMA starvation", "B ran out partway through word 2. The complete PCM half got out. The following nine dry samples were lost."],
    late: ["Late DMA refill", "The late refill put more data in B’s queue. Output stayed off until a new grant."],
    halt: ["Halted CPU", "With B’s CPU halted, PIO sent the authorized data through the finite window and released."],
    haltbad: ["Halted CPU and lost sync", "B’s CPU stayed halted throughout the capture. The PIO comparator rejected the missing number without help from the CPU."]
  };
  const presets = [...$("presets").querySelectorAll("button")];
  const lines = [...$("raster").querySelectorAll(".gate-line")];
  const picker = $("take"), bit = $("bit"), frame = $("frame");
  for (const [key, [title]] of Object.entries(texts)) {
    if (cases[key]) picker.add(new Option(title, key));
  }
  for (let i=0; i<8; i++) {
    const x = document.createElement("span");
    x.textContent = i*32;
    $("raster").firstElementChild.append(x);
  }
  let current;
  function inspect() {
    const j = +bit.value;
    const driven = boards.filter((b,i) => current.oe[i][j]==="1");
    $("needle").style.left = (j+.5)/2.56 + "%";
    $("pos").textContent = current.n + " · bit " + j + " · word " + (j >> 5);
    $("read").dataset.clash = driven.length>1 && picker.value!=="base";
    $("read").textContent = driven.length ?
      driven.map(b => b + " sends " + current.value[boards.indexOf(b)][j]).join("   ·   ") :
      "All three outputs released";
  }
  function draw() {
    const key = picker.value;
    const {result:r,frames} = cases[key];
    current = frames.find(t => t.n===+frame.value);
    for (const p of presets) p.setAttribute("aria-pressed", p.dataset.take===key);
    lines.forEach((line,i) => {
      line.replaceChildren();
      for (const part of current.oe[i].matchAll(/1+/g)) {
        const bar = document.createElement("i");
        Object.assign(bar.style, {left:part.index/2.56+"%", width:part[0].length/2.56+"%", background:colors[i]});
        line.append(bar);
      }
    });
    const voters = boards.filter((b,i)=>r.mask&(1<<i)).join(" ");
    const votes = r.session ? "ACK " + voters + "   ·   Map 2 accepted by " + (r.granted || "no board") + "   ·   " : "";
    $("votes").textContent = key==="base" ? "Dedicated outputs   ·   Three physical wires" :
      votes + r.multiple + " positions with multiple writers   ·   " + r.opposed + " opposed";
    $("story").textContent = texts[key][1];
    inspect();
  }
  function home() { bit.value=133; frame.value=32768; draw(); }
  for (const p of presets) p.onclick=()=>{picker.value=p.dataset.take;home();};
  picker.onchange=home;
  $("home").onclick=home;
  bit.oninput=inspect;
  frame.oninput=draw;
  sound.preview($("story"), 'writers', 'Four beats follow the selected bit across the capture. Bass marks each frame. Each writer jumps an octave on a one. The selected frame gets an accent.', () => {
    const j = +bit.value;
    return sound.notes(cases[picker.value].frames.flatMap((f,i) => {
      const at = i * .5;
      const notes = [[at, 38, .2, .11]];
      boards.forEach((b,k) => {
        if (f.oe[k][j] === "1") notes.push([at+.1, voice(b)+12*Number(f.value[k][j]), .36, f === current ? .2 : .12]);
      });
      return notes;
    }));
  });
  const accepted = Object.values(results).flatMap(s => Object.entries(s)
    .filter(([key]) => !["missed","base","interval","periodic","pad"].includes(key))
    .map(([,row]) => row));
  const checked = accepted.reduce((s,t)=>s+t.scored,0);
  const minimum = Math.min(...accepted.filter(t=>t.minimum).map(t=>t.minimum[0]));
  const wrong = accepted.reduce((s,t)=>s+t.wrong,0);
  $("evidence").textContent = "The exact-frame trials covered " + checked.toLocaleString("en-US") +
    " bit positions with " + wrong + " wrong writers. The smallest apparent gap between different writers was " +
    (minimum/1000).toFixed(3) + " µs. The replay shows one measured pass around the handover. The downloads include all final repetitions.";
  function save(content,type,name) {
    const link=document.createElement("a");
    link.href=URL.createObjectURL(new Blob([content],{type}));
    link.download="R67-"+name;
    link.click();
    setTimeout(()=>URL.revokeObjectURL(link.href),1000);
  }
  $("download").onclick=()=>save(Uint8Array.from(atob(compressed), c=>c.charCodeAt(0)), "application/x-xz", "captures.tar.xz");
  $("results").onclick=()=>save(JSON.stringify(results,null,2)+"\n","application/json","measurements.json");
  picker.value="interval";
  home();
}
