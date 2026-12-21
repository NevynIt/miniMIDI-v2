const get = (id) => document.getElementById(id);
const tr = get("tracks");
const timeline = [
  "Four kicks of increasing strength",
  "The Reed chord holds",
  "Delta’s Bell replies at 4.125 s",
  "The Bell tail fades",
  "Kit and bass drop out",
  "The break stays open",
  "The rhythm section returns",
  "The band plays to the stop",
];
const style = ["Four kicks", "Reed", "Reply", "Tail", "Break", "Break", "Return", "Stop"];
tr.innerHTML = timeline
  .map(
    (a, i) =>
      '<button data-cue="' +
      i +
      '" title="' +
      a +
      '" aria-label="Cue bar ' +
      (i + 1) +
      " · " +
      a +
      '"><b>' +
      (i + 1) +
      "</b><small>" +
      style[i] +
      "</small></button>",
  )
  .join("");
const tracks = [...tr.querySelectorAll("button")],
  play = get("listen");
let ctx,
  buffers = [],
  source,
  origin = 0,
  offset = 0,
  track = 0,
  timer = 0;
function showBeat(at) {
  let bar = Math.max(0, Math.min(7, Math.floor(at / 2)));
  tracks.forEach((b, i) => b.setAttribute("aria-current", String(i === bar)));
  get("positionTime").textContent = Math.floor(at) + " / 16 s";
  get("cue").textContent = track === 1 && [2, 3].includes(bar) ? "Alpha carries on alone" : timeline[bar];
}
const pref = "minimidi.sound",
  sound = get("sound");
let enabled = false,
  tabOnly = false,
  request = 0,
  loading = false,
  output;
function controls() {
  sound.textContent = enabled ? "Mute sound" : "Enable sound";
  sound.setAttribute("aria-pressed", String(enabled));
  play.textContent = loading ? "Loading…" : source ? "Pause" : enabled ? "Play" : "Enable sound & play";
  play.setAttribute("aria-pressed", String(!!source));
  play.disabled = loading;
}
function at() {
  return source ? Math.min(16, Math.max(0, ctx.currentTime - origin)) : offset;
}
function halt() {
  // A late decode must never restart playback after Stop, mute or navigation.
  request++;
  loading = false;
  clearInterval(timer);
  if (source) {
    source.onended = null;
    source.stop();
    source.disconnect();
    source = null;
  }
  controls();
}
function pause() {
  offset = at();
  halt();
  showBeat(offset);
}
function prefer(on) {
  enabled = on;
  if (!enabled) pause();
  else controls();
}
function remember(on) {
  prefer(on);
  try {
    localStorage.setItem(pref, on ? "on" : "off");
    tabOnly = false;
  } catch {
    tabOnly = true;
  }
}
function restore() {
  if (tabOnly) return;
  try {
    prefer(localStorage.getItem(pref) === "on");
  } catch {
    controls();
  }
}
sound.onclick = () => remember(!enabled);
window.addEventListener("storage", (e) => {
  if (e.key === null || e.key === pref) {
    tabOnly = false;
    restore();
  }
});
window.addEventListener("pageshow", restore);
window.addEventListener("pagehide", pause);
document.addEventListener("visibilitychange", () => {
  if (document.hidden) pause();
});
restore();
function start() {
  halt();
  if (offset >= 15.997) offset = 0;
  source = ctx.createBufferSource();
  source.buffer = buffers[track];
  source.connect(output);
  source.onended = () => {
    offset = 0;
    halt();
    showBeat(0);
  };
  origin = ctx.currentTime - offset;
  source.start(0, offset);
  controls();
  showBeat(offset);
  timer = setInterval(() => showBeat(at()), 70);
}
async function loadTake(file) {
  const r = await fetch(file);
  if (!r.ok) throw Error(file);
  return ctx.decodeAudioData(await r.arrayBuffer());
}
async function launch() {
  if (!enabled) remember(true);
  const current = ++request;
  loading = true;
  controls();
  try {
    if (!ctx) {
      ctx = new (window.AudioContext || window.webkitAudioContext)();
      output = ctx.createGain();
      output.gain.value = 0.65;
      output.connect(ctx.destination);
    }
    await ctx.resume();
    if (current !== request) return;
    if (!buffers.length) buffers = await Promise.all(["duet.flac", "solo.flac"].map(loadTake));
    if (current === request && enabled && !document.hidden) start();
  } catch {
    if (current !== request) return;
    halt();
    get("cue").textContent = "The audio could not load. Check your connection and try again.";
  }
}
play.onclick = () => {
  if (source) pause();
  else launch();
};

get("stop").onclick = () => {
  halt();
  offset = 0;
  showBeat(0);
};
for (const b of tracks)
  b.onclick = () => {
    offset = Number(b.dataset.cue) * 2;
    if (source) start();
    else showBeat(offset);
  };
document.querySelectorAll("[data-take]").forEach(
  (el) =>
    (el.onclick = () => {
      offset = at();
      track = Number(el.dataset.take);
      document
        .querySelectorAll("[data-take]")
        .forEach((el, i) => el.setAttribute("aria-pressed", String(i === track)));
      if (source) start();
      else showBeat(offset);
    }),
);
showBeat(0);
