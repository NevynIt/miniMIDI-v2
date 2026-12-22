import { initSound, soundEnabled, soundRevision } from "./sound.js";
import "./sampler.css";
import "./sound.css";
import { reedView } from "./reed.js";
import { nightView } from "./night.js";
import { octaveView } from "./octaves.js";
import { usbView } from "./usb.js";
import { piView } from "./pizero.js";
import { cardView } from "./card.js";
import { concertView } from "./concert.js";
import { attachSampler, forgetSet } from "./sampler.js";
import catalog from "./catalog.json";
import { scan, walk, accepted, type Item, type Files } from "./scan";
import { compare } from "./engine.js";
import { bindPlayer } from "./player.js";
import { demoFiles, demoTiles } from "./demo";
initSound();
const ab = compare();
const get = (id: string) => document.getElementById(id)!;
const search = get("search") as HTMLInputElement,
  demo = get("demo") as HTMLButtonElement,
  folder = get("folder") as HTMLButtonElement,
  input = get("files") as HTMLInputElement;
type Library = "catalog" | "demo" | "local";
let library: Library = "catalog";
let comparisonFiles = false;
const nav = document.querySelector("nav")!,
  results = get("results"),
  progress = get("progress");
const leaf = (path: string) => path.split("/").pop()!;
let overrides = new Map<string, { name: string; credit: string }>();
async function readOverrides(files: Files) {
  const entries = new Map<string, { name: string; credit: string }>();
  for (const [path, f] of files) {
    if (leaf(path).toLowerCase() !== "library.json" || f.size > 512000)
      continue;
    try {
      const doc = JSON.parse(await f.text());
      if (doc.version !== 1 || !Array.isArray(doc.instruments)) continue;
      for (const x of doc.instruments) {
        if (
          typeof x?.path === "string" &&
          typeof x.name === "string" &&
          typeof x.credit === "string"
        )
          entries.set(path.slice(0, -12) + x.path, {
            name: x.name,
            credit: x.credit,
          });
      }
    } catch {
      continue;
    }
  }
  return entries;
}
const references = new Map<string, (typeof catalog)[number]>();
for (const d of catalog)
  for (const k of [leaf(d.path), d.alias])
    if (k) references.set(k.toLowerCase(), d);
function element(tag: string, text = "", cls = "") {
  const e = document.createElement(tag);
  e.className = cls;
  e.textContent = text;
  return e;
}
let filter = "",
  urls: string[] = [];
function render(items: Item[], files?: Files) {
  const suggestions = library === "catalog";
  const isDemo = library === "demo";
  results.classList.toggle("demo", isDemo);
  results.replaceChildren();
  nav.replaceChildren();
  nav.hidden = isDemo || !items.length;
  filter = "";
  search.value = "";
  const sections = new Map<string, HTMLElement>();
  for (const item of items) {
    const { path, patches, bank, cover, warning } = item;
    const own = overrides.get(path);
    const ref =
      own || isDemo ? undefined : references.get(leaf(path).toLowerCase());
    const tile = isDemo ? demoTiles.get(path) : ref?.tile;
    const name = own?.name || ref?.name || leaf(path).replace(/\.[^.]+$/, "");
    const soundfont = /\.sf[23]$/i.test(path);
    const format = soundfont ? "SoundFont" : "Decent Sampler";
    const category = isDemo
      ? "Demo"
      : soundfont
        ? path.split("/").at(-2) || "SoundFonts"
        : format;
    if (!sections.has(category)) {
      const section = element("section"),
        grid = element("div", "", "cards");
      if (!isDemo) section.append(element("h3", category));
      section.append(grid);
      results.append(section);
      sections.set(category, grid);
    }
    const card = element("article"),
      line = element("div", "", "line"),
      details = element("details"),
      caption = element("div");
    const playable = patches.length > 0;
    const frame = element(
      playable ? "button" : ref ? "a" : "div",
      "",
      playable ? "coverPlay" : "art",
    );
    frame.setAttribute(
      "aria-label",
      (playable ? "Open player for " : "Source for ") + name,
    );
    if (frame instanceof HTMLAnchorElement && ref) {
      frame.href = ref.source;
      frame.target = "_blank";
      frame.rel = "noopener";
    }
    let art = element(
      "span",
      name.slice(0, 2).toUpperCase(),
      "cover placeholder",
    );
    art.style.setProperty(
      "--shift",
      String([...name].reduce((n, c) => n + c.charCodeAt(0), 0) % 300) + "deg",
    );
    if (cover) {
      const img = new Image();
      img.src = cover;
      img.alt = name;
      img.className = "cover";
      img.loading = "lazy";
      art = img;
    } else if (tile) {
      const [sheet, x, y] = tile;
      art = element("span", "", "cover tile");
      if (import.meta.env.MODE === "card") art.dataset.sheet = String(sheet);
      else art.style.backgroundImage = 'url("./soundfonts-' + sheet + '.png")';
      art.style.backgroundPosition = x + "% " + y + "%";
    }
    frame.append(art);
    caption.append(
      element("strong", name),
      element(
        "small",
        isDemo ? format : own?.credit || ref?.credit || "Local instrument",
      ),
    );
    line.append(
      caption,
      element(
        "span",
        suggestions
          ? format
          : patches.length + (patches.length === 1 ? " preset" : " presets"),
      ),
    );
    if (warning) line.append(element("small", warning, "warning"));
    if (ref) {
      const a = document.createElement("a");
      a.href = ref.source;
      a.rel = "noopener";
      a.target = "_blank";
      a.textContent = ref.via + " ↗";
      a.setAttribute("aria-label", name + " · " + ref.via);
      line.append(a);
    }
    details.append(
      element(
        "summary",
        suggestions ? "Suggested location" : "Presets and files",
      ),
      element("code", path),
    );
    const contents = [...patches, ...(bank?.samples.map((s) => s[0]) || [])];
    if (contents.length) details.append(element("pre", contents.join("\n")));
    card.append(frame, line, details);
    sections.get(category)!.append(card);
    if (playable) {
      card.dataset.presets = String(patches.length);
      bindPlayer(card, name, path, bank);
      if (files) attachSampler(card, files, path, patches, name);
    }
  }
  const buttons = new Map<string, HTMLElement>();
  function apply() {
    let count = 0;
    for (const [key, grid] of sections) {
      let shown = 0;
      for (const card of Array.from(grid.children) as HTMLElement[]) {
        card.hidden =
          !!(filter && filter !== key) ||
          !card.textContent
            ?.toLowerCase()
            .includes(search.value.trim().toLowerCase());
        if (!card.hidden) shown++;
      }
      grid.parentElement!.hidden = !shown;
      count += shown;
    }
    for (const [key, b] of buttons)
      b.setAttribute("aria-pressed", String(key === filter));
    get("status").textContent =
      count + (count === 1 ? " instrument" : " instruments");
    get("empty").hidden = count > 0 || !items.length;
  }
  for (const key of nav.hidden ? [] : ["", ...sections.keys()]) {
    const b = element(
      "button",
      key ? key + " " + sections.get(key)!.childElementCount : "All",
    );
    b.onclick = () => {
      filter = key;
      apply();
    };
    buttons.set(key, b);
    nav.append(b);
  }
  search.oninput = apply;
  apply();
}
function updateView() {
  const comparing = location.hash === "#compare";
  get("viewTitle").textContent = comparing
    ? "Compare SoundFonts"
    : {
        catalog: "Sample library",
        demo: "Demo library",
        local: "Your library",
      }[library];
  if (library === "demo") {
    progress.textContent = comparing
      ? "Switch between Cloud Keys and Copper Pluck as the song plays."
      : "Open a cover to try a phrase, or compare the two generated SoundFonts.";
  } else if (library === "catalog") {
    progress.textContent = comparing
      ? "Play the same song with Cloud Keys and Copper Pluck, or choose two of your own banks."
      : "Browse sources for 75 SoundFonts and 12 Decent Sampler packs. Your files stay on this device.";
  }
  demo.hidden = library !== "catalog" || comparisonFiles;
  nightView(!get("library").hidden && !demo.hidden);
  get("reset").hidden = !demo.hidden;
}
for (const id of ["midi", "pick"]) {
  get(id).addEventListener("change", () => {
    comparisonFiles = true;
    updateView();
  });
}
function route() {
  const active = location.hash === "#compare";
  get("compare").hidden = !active;
  if (
    active &&
    library === "catalog" &&
    !comparisonFiles &&
    !(get("bankA") as HTMLSelectElement).length
  ) {
    const pair = new Map(
      [...demoFiles()].filter(([name]) => name.endsWith(".sf2")),
    );
    ab.update(pair, []);
  }
  const reed = location.hash === "#r90";
  const concert = location.hash === "#r98";
  const studio = location.hash === "#r115";
  const usb = location.hash === "#r134";
  const octaves = location.hash === "#r142";
  const pi = ["#r139", "#r146"].includes(location.hash);
  const detail = pi || reed || concert || studio || usb || octaves;
  get("library").hidden = active || detail;
  document.querySelector<HTMLElement>(".intro")!.hidden = detail;
  document.querySelector<HTMLElement>(".tools")!.hidden = detail;
  get("reedBack").hidden = !detail;
  reedView(reed);
  concertView(concert);
  cardView(studio);
  usbView(usb);
  piView(pi);
  octaveView(octaves);
  const toggle = get("toggle") as HTMLAnchorElement;
  toggle.href = active ? "#library" : "#compare";
  toggle.setAttribute(
    "aria-label",
    active ? "Back to instruments" : "Compare SoundFonts",
  );
  const extra = document.createElement("span");
  extra.textContent = active ? " to instruments" : " SoundFonts";
  toggle.replaceChildren(active ? "Back" : "Compare", extra);
  updateView();
  if (!active) ab.stop();
  document
    .querySelectorAll("dialog[open]")
    .forEach((dialog) => (dialog as HTMLDialogElement).close());
}
window.onhashchange = route;
route();
async function load(files: Files, isDemo: boolean, requested: number) {
  const next: string[] = [];
  const items = await scan(files, (b) => {
    const src = URL.createObjectURL(b);
    next.push(src);
    return src;
  });
  overrides = await readOverrides(files);
  const banks: Files = (window as any).instrumentEngine.names;
  banks.clear();
  for (const i of items)
    if (!i.bank && i.patches.length) banks.set(i.path, files.get(i.path)!);
  ab.update(
    banks,
    [...files.values()].filter((f) => /\.midi?$/i.test(f.name)),
  );
  urls.forEach((u) => URL.revokeObjectURL(u));
  urls = next;
  library = isDemo ? "demo" : "local";
  forgetSet();
  render(items, files);
  updateView();
  if (isDemo) {
    const play = requested === soundRevision() && soundEnabled();
    if (location.hash === "#compare") {
      if (play) get("abPlay").click();
    } else if (!get("library").hidden) {
      results.querySelector<HTMLButtonElement>(".coverPlay")?.click();
      if (play) get("riff").click();
    }
  } else {
    progress.textContent = items.length
      ? "Files stay on this device. Check filename matches against the credits that came with your instruments."
      : "No instruments found. Choose an extracted folder with SoundFonts or Decent Sampler presets.";
  }
}
async function run(getFiles: () => Promise<Files>, isDemo = false) {
  const prev = progress.textContent;
  folder.disabled = demo.disabled = true;
  progress.textContent = isDemo
    ? "Preparing demo…"
    : "Reading local instruments…";
  try {
    const requested = soundRevision();
    await load(await getFiles(), isDemo, requested);
  } catch (e) {
    progress.textContent =
      e instanceof DOMException && e.name === "AbortError"
        ? prev
        : "Could not open folder. Try a smaller folder or check read permissions.";
  } finally {
    folder.disabled = demo.disabled = false;
  }
}
demo.onclick = () => run(async () => demoFiles(), true);
folder.onclick = () => {
  if (!(window as any).showDirectoryPicker) {
    input.click();
    return;
  }
  run(async () => {
    const files: Files = new Map();
    await walk(
      await (window as any).showDirectoryPicker({ mode: "read" }),
      files,
    );
    return files;
  });
};
input.onchange = () =>
  run(async () => {
    const files: Files = new Map();
    for (const file of input.files!)
      if (accepted.test(file.name))
        files.set(file.webkitRelativePath.split("/").slice(1).join("/"), file);
    input.value = "";
    return files;
  });
get("reset").onclick = () => {
  history.replaceState(null, "", location.pathname + location.search);
  location.reload();
};
// Lead with the illustrated banks. Decent Sampler covers come from a user's folder.
render(
  [...catalog]
    .sort((a, b) => Number(!!b.tile) - Number(!!a.tile))
    .map((d) => ({ path: d.path, patches: [] })),
);
