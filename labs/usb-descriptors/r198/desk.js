// DESK
const $ = (id) => document.getElementById(id),
  say = (s) => ($("status").textContent = s);
let queue = [],
  cur,
  idx = -1,
  lane = 0,
  pat = 0,
  j = 0,
  ctx,
  gain,
  source,
  on = false,
  loading = 0;
function sound(v, save = false) {
  on = v;
  if (gain) gain.gain.value = v ? 0.68 : 0;
  $("sound").textContent = v ? "Mute sound" : "Enable sound";
  $("sound").setAttribute("aria-pressed", String(v));
  if (save)
    try {
      localStorage.setItem("minimidi.sound", v ? "on" : "off");
    } catch {}
}
function restore() {
  try {
    sound(localStorage.getItem("minimidi.sound") === "on");
  } catch {}
}
restore();
addEventListener("pageshow", restore);
addEventListener("storage", (e) => {
  if (!e.key || e.key === "minimidi.sound") sound(e.newValue === "on");
});
$("sound").onclick = () => sound(!on, true);
const MiB = 1048576;
function safe(tree, name) {
  requireFit(
    name &&
      !name.startsWith("/") &&
      !/[\\:\x00-\x1f]/.test(name) &&
      !name
        .split("/")
        .some((s) => s === "." || s === ".." || s in Object.prototype) &&
      !(name in tree),
    "Unsafe or duplicate path: " + name,
  );
}
async function unzip(raw, budget) {
  const tree = Object.create(null);
  for (const entry of archive(raw)) {
    safe(tree, entry.name);
    requireFit(
      (budget.left -= entry.size) >= 0,
      "Expanded input exceeds 128 MiB",
    );
    tree[entry.name] = await entry.read();
  }
  return tree;
}
function projects(tree, raw, out, bad) {
  const banks = new Map();
  for (const path of Object.keys(tree).sort()) {
    if (
      !/\.ncs$/i.test(path) ||
      path.split("/").some((x) => x === "__MACOSX" || x.startsWith("._"))
    )
      continue;
    try {
      const bytes = tree[path],
        song = read(bytes);
      const pack =
        path.replace(/(^|\/)(Sessions\/)?[^/]+$/i, "") || "Standalone";
      if (!banks.has(pack)) {
        const bank = new Map();
        for (const [name, b] of Object.entries(tree)) {
          const m = name.match(/^(.*)\/PCM\/(\d+)[^/]*\.wav$/i);
          if (m && m[1] === pack)
            try {
              requireFit(!bank.has(+m[2]), "Duplicate slot");
              bank.set(+m[2], wave(b));
            } catch (e) {
              bad.push(name + " " + e.message);
            }
        }
        banks.set(pack, bank);
      }
      const label = new TextDecoder()
        .decode(bytes.slice(16, 48))
        .split("\0")[0]
        .trim();
      out.push({
        song,
        bytes,
        original: bytes,
        pack,
        path,
        name: path.split("/").pop().slice(0, -4) + " · " + label,
        bank: banks.get(pack),
        tree,
        raw,
      });
    } catch (e) {
      bad.push(path + " " + e.message);
    }
  }
}
async function openFiles(input) {
  const files = [...input.files];
  input.value = "";
  if (!files.length) return;
  const token = ++loading;
  const state = $("importState");
  const progress = (text) => {
    if (token === loading) state.textContent = text;
  };
  progress("Loading local projects…");
  $("warnings").textContent = "";
  let current = "";
  await new Promise((resolve) =>
    requestAnimationFrame(() => setTimeout(resolve, 0)),
  );
  try {
    requireFit(
      files.length <= 8192 && files.reduce((s, f) => s + f.size, 0) <= 64 * MiB,
      "Limit 64 MiB / 8192 files",
    );
    const budget = { left: 128 * MiB },
      tree = Object.create(null),
      out = [],
      bad = [];
    for (const [i, f] of files.entries()) {
      if (token !== loading) return;
      current = f.name;
      progress("Loading " + (i + 1) + " / " + files.length + " · " + current);
      requireFit(
        input.id === "folder" || /\.(zip|ncs)$/i.test(current),
        "Choose a Pack ZIP, NCS session or Pack folder.",
      );
      const path = f.webkitRelativePath || f.name,
        raw = new Uint8Array(await f.arrayBuffer());
      if (input.id === "files" && /\.zip$/i.test(path)) {
        const before = out.length;
        projects(await unzip(raw, budget), raw, out, bad);
        if (before === out.length)
          bad.push(current + " has no supported .ncs sessions");
      } else {
        safe(tree, path);
        tree[path] = raw;
        budget.left -= raw.length;
        requireFit(budget.left >= 0, "Expanded limit");
      }
    }
    current = "";
    projects(tree, null, out, bad);
    requireFit(out.length, bad.join(" · ") || "No supported NCS found");
    if (token !== loading) return;
    queue = out;
    $("project").replaceChildren();
    const groups = new Map();
    queue.forEach((p, i) => {
      if (!groups.has(p.pack)) {
        const g = document.createElement("optgroup");
        g.label = p.pack;
        groups.set(p.pack, g);
        $("project").append(g);
      }
      groups.get(p.pack).append(new Option(p.name, i));
    });
    $("warnings").textContent = bad.length
      ? "Skipped · " + bad.join(" · ")
      : "";
    select(0, false);
    progress("");
    say(queue.length + " projects ready · local only");
  } catch (e) {
    if (token !== loading) return;
    const message =
      "Open failed · " +
      (current ? current + " · " : "") +
      (e instanceof RangeError ? "Truncated or damaged file" : e.message) +
      ". Check the file or try another Pack. Previous selection kept.";
    progress(source ? message : "");
    if (!source) say(message);
  }
}
for (const id of ["files", "folder"])
  $(id).onchange = (e) => openFiles(e.target);
function sketch() {
  const song = example(false);
  song.tracks.forEach((lane, i) => {
    lane.name = "Voice " + (i + 1);
    for (const pat of lane.patterns) pat.end = 31;
  });
  return song;
}
$("pitch").oninput = () => ($("key").textContent = $("pitch").value);
$("tempo").onchange = () => {
  stop();
  cur.song.bpm = Math.max(40, Math.min(240, Math.round(+$("tempo").value)));
  grid();
};
$("chain").onclick = () => {
  stop();
  cur.song.tracks[lane].chain = [pat];
  grid();
};
function demo(mode) {
  const rhythm = mode === "rhythm",
    bank = new Map(),
    base = { name: "Signal Steps", pack: "Original · " + mode, bank };
  if (mode === "free") return { ...base, song: sketch() };
  const bytes = exchange.fixture(rhythm ? "Rhythm" : "Tracks");
  bytes[12] = 1;
  bytes[53] = 50;
  for (let i = 0; i < 64; i++) {
    const drum = i >= 16 && i < 48;
    const o = rhythm
      ? 996 + i * 2600
      : i < 16
        ? 1636 + 3240 * i
        : drum
          ? 52724 + 1704 * (i - 16)
          : 0x1a5fc + 3240 * (i - 48);
    bytes.set([15, 0, 3, 0], o);
    for (let k = 0; k < 32; k++)
      bytes[rhythm ? o - 252 + k * 8 : drum ? o - 96 + k : o - 895 + k * 28] =
        7;
  }
  if (rhythm) {
    const tone = Int16Array.from(
      range(11520),
      (n) => 24000 * Math.sin(n * 0.065) * Math.exp(-n / 2400),
    );
    for (const k of range(32)) bank.set(bytes[745 + 8 * k], tone);
    bank.set(0, tone);
  } else {
    bytes.set(copper, 0x26d14);
    bytes.set(copper, 0x26d14 + 340);
  }
  return {
    ...base,
    bytes,
    original: bytes,
    path: "Signal.ncs",
    song: read(bytes),
  };
}
const demos = Object.fromEntries(
  ["tracks", "rhythm", "free"].map((k) => [k, demo(k)]),
);
function details() {
  const { song, bytes, bank } = cur;
  $("report").textContent = bytes
    ? bank.size +
      " sample slots · " +
      (song.rhythm
        ? "Estimated defaults and pitch (72 = unity), one-shots"
        : "Embedded patches · up to six voices each · external MIDI silent") +
      " · One voice per sample track. Each hit cuts its previous tail. Approximate mono mix, no automation or FX. Missing sounds skipped. Scene tails cut."
    : "Free sketch · eight pitched lanes, original Copper patch · save JSON sketch only.";
  if (bytes && song.rhythm) {
    const uncertain = song.tracks.flatMap((track, i) =>
      bytes[167148 + i] !== bytes[167190 + 41 * i] &&
      track.patterns.some((p) =>
        p.steps.some((s) => s.notes.some((n) => n.sample === 255)),
      )
        ? [i + 1]
        : [],
    );
    if (uncertain.length)
      $("report").textContent +=
        " Conflicting default slots on lanes " +
        uncertain.join(", ") +
        ". Using the 41-byte records.";
  }
  if (bytes && !bank.size)
    $("report").textContent +=
      " No PCM loaded. Open the complete Pack to hear samples.";
  $("compare").textContent = "";
  if (bytes && !song.rhythm)
    try {
      const ref = parseTracks(bytes.slice().buffer);
      const matches = song.tracks
        .flatMap((t, i) =>
          t.patterns.map(
            (p, k) =>
              p.end ===
              ref.patterns[[0, 1, 4, 5, 6, 7, 2, 3][i]][k].settings.playbackEnd,
          ),
        )
        .filter(Boolean).length;
      $("compare").textContent =
        "Web Tracks · " +
        ref.name +
        " · " +
        ref.tempo +
        " BPM · " +
        matches +
        "/64 pattern ends agree";
    } catch (e) {
      $("compare").textContent =
        "Web Tracks comparison unavailable · " + e.message;
    }
}
function select(i, resume = !!source, item = queue[i]) {
  if (!item) return;
  stop("Ready");
  cur = item;
  idx = i;
  lane = pat = j = 0;
  $("project").value = String(i);
  $("pack").textContent =
    (idx < 0 ? "" : idx + 1 + " / " + queue.length + " · ") + cur.pack;
  $("title").textContent = cur.name;
  $("lane").replaceChildren(
    ...cur.song.tracks.map((t, i) => new Option(t.name, i)),
  );
  $("pattern").value = "0";
  $("prev").disabled = i <= 0;
  $("next").disabled = i >= queue.length - 1;
  for (const k of Object.keys(demos))
    $(k).setAttribute(
      "aria-pressed",
      String(
        k === (!cur.bytes ? "free" : cur.song.rhythm ? "rhythm" : "tracks"),
      ),
    );
  details();
  grid(true);
  if (resume) start();
}
$("project").onchange = (e) => select(+e.target.value);
$("prev").onclick = () => select(idx - 1);
$("next").onclick = () => select(idx + 1);
for (const k of Object.keys(demos))
  $(k).onclick = () => {
    const i = queue.findIndex(
      (p) => k !== "free" && p.song.rhythm === (k === "rhythm"),
    );
    select(i, false, queue[i] || demos[k]);
  };
$("pattern").replaceChildren(
  ...range(8).map((n) => new Option("Pattern " + (n + 1), n)),
);
$("lane").onchange = () => {
  lane = +$("lane").value;
  grid(true);
};
$("pattern").onchange = () => {
  pat = +$("pattern").value;
  grid(true);
};
const pattern = () => cur.song.tracks[lane].patterns[pat];
function offset() {
  const i = lane * 8 + pat;
  if (cur.song.rhythm) return 743 + i * 2600 + j * 8;
  if (i >= 16 && i < 48) return 52724 + 1704 * (i - 16) - 128 + j;
  const base =
    (i < 16 ? 1636 + 3240 * i : 0x1a5fc + 3240 * (i - 48)) - 896 + j * 28;
  return base + 7 + 4 * range(6).find((k) => cur.bytes[base] & (1 << k));
}
function grid(first = false) {
  const { steps, start, end } = pattern();
  $("sketch").hidden = !!cur.bytes;
  $("tempo").value = cur.song.bpm;
  $("chainInfo").textContent =
    "Playing patterns " +
    cur.song.tracks[lane].chain.map((x) => x + 1).join(" → ");
  if (first)
    j = Math.max(
      0,
      steps.findIndex((s) => s.notes.length),
    );
  $("grid").replaceChildren(
    ...steps.map((s, k) => {
      const el = document.createElement("button");
      el.textContent = k + 1;
      el.className = (s.notes.length ? "lit " : "") + (j === k ? "chosen" : "");
      el.setAttribute(
        "aria-label",
        "Step " + (k + 1) + " · " + s.notes.length + " notes",
      );
      el.onclick = () => {
        j = k;
        if (!cur.bytes) {
          stop();
          s.notes = s.notes.length
            ? []
            : [{ key: +$("pitch").value, vel: 96, gate: 6, delay: 0 }];
        }
        grid();
        $("grid").children[k].focus();
      };
      return el;
    }),
  );
  const note = steps[j].notes[0];
  $("apply").disabled = !note;
  $("vel").value = note?.vel || 96;
  $("step").textContent =
    "Step " +
    (j + 1) +
    (note ? " · key " + note.key + " · velocity " + note.vel : " · empty");
  $("tip").textContent =
    "Range " +
    (start + 1) +
    "–" +
    (end + 1) +
    (cur.bytes ? " · first note or shared roll velocity" : " · tap to toggle");
  $("agree").checked = false;
  review();
}
function review() {
  const b = cur.bytes,
    delta = [];
  if (b && b !== cur.original)
    b.forEach((x, i) => {
      if (x !== cur.original[i])
        delta.push("0x" + i.toString(16) + " " + cur.original[i] + " → " + x);
    });
  let can = false,
    msg = "";
  if (b)
    try {
      exchange.parse(b);
      can = true;
      msg =
        "Exchange carries original NCS + lane 1 pattern 1 only. Edits elsewhere are lost. Sound, probability, other parts and FX stay outside the phrase.";
    } catch (e) {
      msg = e.message;
    }
  $("diff").textContent =
    (delta.join(", ") || "No native changes") + " · " + msg;
  $("save").disabled = !$("agree").checked;
  $("send").disabled = !can || $("save").disabled;
}
$("agree").onchange = review;
$("apply").onclick = () => {
  stop("Edited · press Play to hear");
  const v = +$("vel").value;
  if (cur.bytes) {
    const b = cur.bytes.slice();
    b[offset()] = v;
    cur.song = read(b);
    cur.bytes = b;
  } else pattern().steps[j].notes[0].vel = v;
  grid();
};
$("undo").onclick = () => {
  stop("Reverted");
  cur.bytes = cur.original;
  cur.song = cur.bytes ? read(cur.bytes) : sketch();
  grid(true);
};
async function save(mmp) {
  const { tree, bytes, original, path, raw, song } = cur;
  try {
    let b = bytes,
      name = "Studio-copy.ncs";
    if (mmp) {
      const assets = {
        "original.ncs": original,
        "path.txt": new TextEncoder().encode(path),
      };
      if (raw) assets["source.zip"] = raw;
      else if (tree && Object.keys(tree).length > 1)
        assets["source.zip"] = fflate.zipSync(tree, { level: 0 });
      b = exchange.bundle(exchange.parse(bytes), assets);
      requireFit(b.length <= 64 * MiB, "MMP exceeds 64 MiB");
      exchange.unpack(b);
      name = "Phrase.mmp";
    } else if (!bytes) {
      b = JSON.stringify(song);
      name = "Sketch.json";
    } else if (tree && (raw || Object.keys(tree).length > 1)) {
      const next = { ...tree, [path]: bytes };
      b = fflate.zipSync(next, { level: 0 });
      const check = await unzip(b, { left: 128 * MiB });
      requireFit(
        Object.keys(next).length === Object.keys(check).length &&
          Object.entries(next).every(
            ([k, v]) =>
              v.length === check[k]?.length &&
              v.every((x, i) => check[k][i] === x),
          ),
        "Archive verification failed",
      );
      name = "Pack-copy.zip";
    }
    const a = document.createElement("a");
    a.download = name;
    a.href = URL.createObjectURL(new Blob([b]));
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 30000);
  } catch (e) {
    say("Save refused · " + e.message);
  }
}
$("send").onclick = () => save(true);
$("save").onclick = () => save(false);
const lights = range(8).map(() => document.createElement("i"));
$("meter").append(...lights);
let ahead, timer;
function stop(msg = "Stopped") {
  clearTimeout(timer);
  if (ahead) {
    ahead.src.stop();
    ahead.src.disconnect();
    ahead = null;
  }
  if (source) {
    source.onended = null;
    source.stop();
    source.disconnect();
    source = null;
  }
  lights.forEach((el) => (el.className = ""));
  $("grid").querySelector(".now")?.classList.remove("now");
  $("position").value = 0;
  $("counter").textContent = "";
  say(msg);
}
// Schedule a second scene against the audio clock while the current one plays.
function prepare(scene, solo, when = 0) {
  const r = renderScene(solo ? { ...cur, solo: lane } : cur, scene);
  const b = ctx.createBuffer(1, r.pcm.length, 48000);
  b.copyToChannel(r.pcm, 0);
  const src = ctx.createBufferSource();
  src.buffer = b;
  src.connect(gain);
  const t0 = Math.max(when, ctx.currentTime);
  src.start(t0);
  return { src, b, t0, stats: r.stats, peak: r.peak, marks: r.marks };
}
function start(all = false, solo = false, n = 0) {
  const ready = ahead && n ? ahead : null;
  if (ready) ahead = null;
  stop();
  try {
    if (!ctx) {
      ctx = new AudioContext();
      gain = ctx.createGain();
      gain.connect(ctx.destination);
      sound(on);
    }
    ctx.resume().catch((e) => stop(e.message));
    const list = solo
        ? [{ name: "Pattern " + (pat + 1), chains: range(8).map(() => [pat]) }]
        : scenes(cur.song, cur.bytes),
      scene = list[n];
    const { src, b, t0, stats, peak, marks } = ready || prepare(scene, solo);
    source = src;
    if (n + 1 < list.length)
      timer = setTimeout(() => {
        if (source !== src) return;
        try {
          ahead = prepare(list[n + 1], false, t0 + b.duration);
        } catch (e) {
          stop("Cannot queue next scene · " + e.message);
        }
      }, 80);
    src.onended = () => {
      if (source !== src) return;
      source = null;
      src.disconnect();
      if (n + 1 < list.length) start(all, solo, n + 1);
      else if (!solo && $("stay").checked) start(all);
      else if (all && idx + 1 < queue.length) {
        select(idx + 1, false);
        start(true);
      } else stop(all ? "Queue complete" : "Finished");
    };

    say(
      "Playing · " +
        scene.name +
        " · " +
        (n + 1) +
        " / " +
        list.length +
        " · " +
        cur.song.bpm +
        " BPM" +
        (peak ? "" : " · Silent scene"),
    );
    const summary =
      "Peak " +
      peak.toFixed(3) +
      " · " +
      stats.hits +
      " notes · " +
      stats.waves +
      " samples · " +
      stats.cuts +
      " tail cuts · " +
      stats.missing +
      " missing · " +
      stats.midi +
      " MIDI skipped · " +
      stats.rejected +
      " rejected / " +
      stats.silentSynth +
      " silent patches · " +
      stats.conflicts +
      " ambiguous defaults";
    let m = 0;
    function tick() {
      if (source !== src) return;
      const t = ctx.currentTime - t0;
      $("position").value = (n + Math.min(1, t / b.duration)) / list.length;
      $("counter").textContent =
        t.toFixed(1) + " / " + b.duration.toFixed(1) + " s · " + summary;
      while (m < marks.length && marks[m][0] <= t * 48000) {
        const [, l, p, k] = marks[m++];
        lights[l].classList.toggle("hit");
        if (l === lane) {
          $("grid").querySelector(".now")?.classList.remove("now");
          if (p === pat) $("grid").children[k].classList.add("now");
        }
      }
      requestAnimationFrame(tick);
    }
    tick();
  } catch (e) {
    stop("Cannot play · " + e.message);
  }
}
$("all").onclick = () => {
  if (queue.length) select(0, false);
  start(true);
};
$("play").onclick = () => start();
$("stop").onclick = () => stop();
$("solo").onclick = () => start(false, true);
if (location.protocol === "file:")
  document
    .querySelectorAll('a[href="../studio/Studio.html"]')
    .forEach(
      (a) =>
        (a.href =
          "https://ai.dweomyr.it/minimidi/usb-descriptors/studio/Studio.html"),
    );
select(-1, false, demos.tracks);
