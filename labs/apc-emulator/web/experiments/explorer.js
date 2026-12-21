import { db } from "./programme.js";
import { artprint } from "./art.js";
import "./player.js";
const get = (id) => document.getElementById(id);

const entries = Object.values(db),
  tests = entries.filter((d) => d.state),
  ideas = entries.filter((d) => d.category);
const labels = {
  done: "Finished",
  active: "Running",
  wait: "Waiting",
  ready: "Planned",
  hold: "Held",
  held: "Held",
  K: "Core kept",
  P: "Narrowed",
  D: "Set aside",
};
const desc = {
  done: "The round ended. Read its findings for passes and limits.",
  active: "Work is in progress. The test still needs a handoff.",
  wait: "A prerequisite is still open.",
  ready: "The brief exists. Timing, ownership and hardware conditions still apply.",
  hold: "This test needs a decision before it continues.",
  held: "This test needs a decision before it continues.",
  K: "A named trial asks the central question.",
  P: "A narrower version has a trial. The rest remains open.",
  D: "No dedicated trial in the night plan.",
};
const groups = (arr) => [...new Set(arr)];
const esc = (s) =>
  String(s)
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;");
let type = "tests",
  list = [],
  read = "",
  stack = [],
  series = [],
  q = get("q"),
  who = get("who"),
  which = get("which"),
  sectionChoice = get("chapter");
const modes = {
  tests: [
    ["", "All stages"],
    ["left", "Still to finish"],
    ["active", "Running"],
    ["done", "Finished"],
    ["new", "Still to start"],
    ["Panel", "On the panel"],
    ["Offline", "Offline"],
  ],
  ideas: [
    ["", "All decisions"],
    ["K", "Core kept"],
    ["P", "Narrowed"],
    ["D", "Set aside"],
  ],
};
const status = (r) => r.state || r.category;
const badge = (r) => '<span class="badge ' + status(r) + '">' + (labels[status(r)] || status(r)) + "</span>";
const num = (r) => (r.state ? r.id : "Idea " + r.id.slice(1));
const sub = (r) => num(r) + " · " + (r.state ? r.place : r.lab);
const statText = (r) => sub(r) + (r.state ? " · " + r.lab : "");
const options = (el, vals) => {
  el.replaceChildren(...vals.map(([id, text]) => new Option(text, id)));
};
options(who, [["", "All 12 labs"], ...groups(ideas.map((a) => a.lab)).map((t) => [t, t])]);
options(sectionChoice, [["", "All six chapters"], ...groups(tests.map((t) => t.group)).map((t) => [t, t])]);
const painted = new Map();
function draw(r) {
  if (!painted.has(r.id)) painted.set(r.id, artprint(r));
  return painted.get(r.id);
}
function tile(r) {
  return (
    '<button class="tile" data-entry="' +
    r.id +
    '" type="button" aria-haspopup="dialog">' +
    draw(r) +
    '<span class="strip"><span>' +
    esc(sub(r)) +
    "</span>" +
    badge(r) +
    '</span><span class="name">' +
    esc(r.title) +
    '</span><span class="blurb">' +
    esc(r.hook) +
    '</span><span class="by">' +
    (r.state ? esc(r.lab) : r.related.join(" · ") || "Outside tonight’s 37") +
    ' <span aria-hidden="true">↗</span></span></button>'
  );
}
function render() {
  let part = type === "tests" ? tests : ideas,
    stage = which.value;
  list = part.filter((r) => {
    if (who.value && r.lab !== who.value) return false;
    if (type === "tests" && sectionChoice.value && r.group !== sectionChoice.value) return false;
    if (
      stage &&
      !(
        stage === status(r) ||
        stage === r.place ||
        (stage === "left" && r.state !== "done") ||
        (stage === "new" && !["active", "done"].includes(r.state))
      )
    )
      return false;
    const hay = [
      r.id,
      r.lab,
      r.title,
      r.question,
      r.hook,
      r.detail,
      r.group,
      ...r.related,
      ...r.related.map((t) => db[t].lab),
    ]
      .join(" ")
      .toLowerCase();
    return q.value
      .toLowerCase()
      .trim()
      .split(/\s+/)
      .every((t) => hay.includes(t));
  });
  get("found").textContent =
    list.length + " of " + part.length + (type === "tests" ? " rounds" : " original ideas");
  get("prints").innerHTML =
    groups(list.map((r) => r.group))
      .map(
        (group) =>
          '<section class="chapter"><h3>' +
          esc(group) +
          '</h3><div class="wall">' +
          list
            .filter((r) => r.group === group)
            .map(tile)
            .join("") +
          "</div></section>",
      )
      .join("") || '<p class="empty">No matches. Clear the filters or try a different word.</p>';
}
function mode(s, filter = "") {
  type = s;
  let runs = s === "tests";
  get("showrounds").setAttribute("aria-pressed", String(runs));
  get("showideas").setAttribute("aria-pressed", String(!runs));
  get("groupLabel").hidden = !runs;
  get("legendtests").hidden = !runs;
  get("legendideas").hidden = runs;
  options(which, modes[type]);
  which.value = filter;
  sectionChoice.value = "";
  render();
}
function reset() {
  q.value = who.value = which.value = sectionChoice.value = "";
  render();
}
get("showrounds").onclick = () => mode("tests");
get("showideas").onclick = () => mode("ideas");
get("reset").onclick = reset;
for (const el of [q, who, which, sectionChoice]) el.addEventListener("input", render);
document.querySelectorAll("[data-filter]").forEach(
  (b) =>
    (b.onclick = () => {
      reset();
      mode(b.dataset.tab, b.dataset.filter);
      get("collection").scrollIntoView();
    }),
);
const pop = get("viewer");
function openPic(id, rotate = false) {
  let r = db[id];
  if (!r) return;
  if (!pop.open) {
    stack = [];
    series = list.map((x) => x.id);
    if (!series.includes(id)) series = tests.map((x) => x.id);
  } else if (!rotate) {
    stack.push({ read, series });
    series = db[read].related.slice();
  }
  read = id;
  let index = series.indexOf(id);
  get("back").hidden = stack.length === 0;
  get("previous").disabled = index < 1;
  get("next").disabled = index < 0 || index >= series.length - 1;
  get("position").textContent = index < 0 ? "" : index + 1 + " / " + series.length;
  get("large").innerHTML = draw(r);
  get("picinfo").innerHTML = esc(statText(r)) + " &nbsp; " + badge(r);
  get("picname").textContent = r.title;
  get("picbody").textContent = r.detail;
  get("original").textContent = r.state ? "Question in the brief" : "Original proposal title";
  get("prompt").textContent = r.question;
  get("why").textContent = desc[status(r)] || "";
  get("linksTitle").textContent = r.state
    ? "Ideas behind this round"
    : r.related.length
      ? "Where it went"
      : "Why it stops here";
  get("related").innerHTML =
    r.related
      .map((x) => {
        let d = db[x];
        return (
          '<button class="rel" data-entry="' +
          x +
          '"><span>' +
          esc(d.state ? statText(d) : sub(d)) +
          " · " +
          esc(labels[status(d)]) +
          "</span>" +
          esc(d.title) +
          "</button>"
        );
      })
      .join("") || "<p>This would need another test beyond the 37 scheduled briefs.</p>";
  if (!pop.open) pop.showModal();
  pop.scrollTop = 0;
  get("close").focus({ preventScroll: true });
}
document.addEventListener("click", (ev) => {
  let b = ev.target.closest("[data-entry]");
  if (b) openPic(b.dataset.entry);
});
get("close").onclick = () => pop.close();
pop.addEventListener("click", (e) => {
  if (e.target === pop) {
    const b = pop.getBoundingClientRect();
    if (e.clientX < b.left || e.clientX > b.right || e.clientY < b.top || e.clientY > b.bottom) pop.close();
  }
});
get("back").onclick = () => {
  let prev = stack.pop();
  if (prev) {
    series = prev.series;
    openPic(prev.read, true);
  }
};
function nudge(k) {
  const id = series[series.indexOf(read) + k];
  if (id) openPic(id, true);
}
get("previous").onclick = () => nudge(-1);
get("next").onclick = () => nudge(1);
pop.addEventListener("keydown", (e) => {
  if (e.key === "ArrowRight") nudge(1);
  if (e.key === "ArrowLeft") nudge(-1);
});
mode("tests");
