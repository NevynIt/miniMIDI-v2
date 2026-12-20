import start from "./r35.js";

const get = id => document.getElementById(id);
const algos = ["FM2", "FM1", "FM5", "FM32"];
const controls = [];
const data = get("pages");
const status = get("status");
let bundled = true;

function report(message, warn = false) {
  status.textContent = message;
  status.classList.toggle("warn", warn);
}

function show(bank) {
  const count = mask => mask.toString(2).split("1").length - 1;
  let free = 0, longest = 0, other = 0;

  function draw() {
    const mask = bank._mask35();
    get("kit").setAttribute("aria-pressed", bundled);
    get("split").setAttribute("aria-pressed", !bundled);
    get("usage").textContent = count(mask) + " / 8 entries";
    get("load").textContent = mask & 240 ? "Unload VM" : "Load VM";
    get("tip").textContent = bundled
      ? "All four share a table and envelope in three pages. Switch off the last entry to free the kit."
      : "Each algorithm has its own page. All four share one table page and one envelope page.";
    controls.forEach((button, i) => {
      const active = Boolean(mask & (1 << i));
      button.setAttribute("aria-pressed", active);
      button.textContent = active ? "On" : "–";
    });
    let gap = 0;
    free = longest = other = 0;
    const frag = document.createDocumentFragment();
    for (let page = 0; page < 64; ++page) {
      const id = bank._owner35(page);
      const tile = document.createElement(id >= 9 ? "button" : "span");
      let label;
      if (id < 0) {
        ++free;
        longest = Math.max(longest, ++gap);
        tile.className = "gap";
        tile.textContent = page.toString().padStart(2, "0");
        label = "Free";
      } else {
        gap = 0;
        if (id >= 9) {
          ++other;
          tile.className = "data";
          tile.textContent = "D" + id;
          tile.dataset.owner = id;
          label = "Release data group " + id;
          tile.onclick = () => {
            bank._remove35(id);
            draw();
            report("Released D" + id + ". Other pages kept their addresses.");
          };
        } else if (id < 6) {
          tile.className = "fm";
          tile.textContent = bundled ? "FM" : ["LUT", "Env", ...algos][id];
          label = bundled ? "FM kit" : ["FM lookup", "Envelope", ...algos][id];
        } else {
          tile.className = id === 8 ? "vm" : "addon";
          tile.textContent = ["P", "Sin", "VM"][id - 6];
          label = ["Four patches", "Sine table", "Interpreter"][id - 6];
        }
      }
      tile.title = "Page " + page + " · " + label;
      tile.setAttribute("aria-label", tile.title);
      frag.append(tile);
    }
    data.replaceChildren(frag);
    get("dataSize").textContent = other + " KiB";
    get("free").textContent = free;
    get("longest").textContent = longest;
    get("size").textContent = 64 - free - other;
    get("clear").disabled = !other;
    data.setAttribute("aria-label", `64 pages in address order, ${free} free. Largest gap ${longest}.`);
  }

  function result(code) {
    if (code === 4) report(`${free} pages free, but only ${longest} together. Compact and try again. Your sounds stayed loaded.`, true);
    else if (code === 3) report("Out of space. Release a sound or some data, then try again.", true);
    else if (code === 7) report("All 55 data groups are in use. Release one to add a new group.", true);
    else if (code) report("Couldn’t load that layout. Your last setup is intact.", true);
    return code === 0;
  }
  function select(mask) {
    const before = bank._mask35();
    const saved = free;
    if (!result(bank._link35(mask))) return;
    draw();
    if (!(before & 240) && mask & 240) report("VM loaded. Ten pages of code, two for sine and one for the patches. Enable more VM entries to share them.");
    else if ((before & 240) && !(mask & 240)) report(`Last VM entry released. Reclaimed ${free - saved} pages.`);
    else if (!mask) report("All sounds released. Only other data can still occupy pages.");
    else if (saved === free) report(mask & ~before ? "Reused the loaded components. Zero extra pages." : "Other entries still use those pages.");
    else {
      const n = Math.abs(saved - free);
      report(`${n} ${n === 1 ? "page" : "pages"} ${free > saved ? "released" : "loaded"}. The table and envelope are shared.`);
    }
  }
  function reset(pack) {
    bundled = pack;
    if (!result(bank._init35(Number(pack)))) return;
    draw();
    report("Try Load VM. The biggest gap is six pages. Each grey group represents another allocation.");
  }
  data.onpointerover = data.onpointerout = event => {
    const id = event.target.dataset.owner;
    if (id) for (const tile of data.querySelectorAll('[data-owner="' + id + '"]'))
      tile.classList.toggle("active", event.type === "pointerover");
  };
  for (const name of ["Native", "VM"]) {
    const label = document.createElement("span");
    label.textContent = name;
    get("sounds").append(label);
    for (const algo of algos) {
      const i = controls.length;
      const button = document.createElement("button");
      button.className = i >= 4 ? "interpreted" : "native";
      button.setAttribute("aria-label", name + " " + algo);
      button.onclick = () => select(bank._mask35() ^ (1 << i));
      get("sounds").append(button);
      controls.push(button);
    }
  }
  get("load").onclick = () => {
    const mask = bank._mask35();
    select(mask & 240 ? mask & 15 : mask | 16);
  };
  get("pack").onclick = () => {
    const moved = bank._compact35();
    draw();
    report(moved ? `Moved ${moved} KiB during setup. Rebound ${bank._patched35()} addresses. Now ${longest} pages are together.` : "Already compact. Nothing moved.");
  };
  get("clear").onclick = () => {
    for (let i = 9; i < 64; ++i) bank._remove35(i);
    draw();
    report("Cleared all grey groups. Your instruments kept their addresses.");
  };
  get("add").onclick = () => {
    const amount = get("amount");
    if (!amount.reportValidity()) return;
    if (result(bank._fill35(amount.valueAsNumber))) {
      draw();
      report("Added " + amount.value + " KiB of data in the first available gap.");
    }
  };
  get("restart").onclick = () => reset(bundled);
  get("kit").onclick = () => reset(true);
  get("split").onclick = () => reset(false);
  reset(true);
  document.querySelector("main").inert = false;
}
start().then(show).catch(error => {
  report("Couldn’t start the WASM page manager. Refresh to retry.", true);
  console.error(error);
});

const readings = JSON.parse(get("board").textContent);
function timing() {
  const values = readings[get("reads").value];
  const metric = Number(get("percentile").value);
  const number = (stage, image = "r36") => values[stage][image][metric].toFixed(1);
  function rows(target, list) {
    get(target).replaceChildren(...list.map(items => {
      const row = document.createElement("tr");
      items.forEach((value,i) => {
        const cell = document.createElement(i ? "td" : "th");
        cell.textContent = value;
        row.append(cell);
      });
      return row;
    }));
  }
  get("before").textContent = number("packLoadFirst") + " µs";
  get("after").textContent = number("packLoadFirst","r36p") + " µs";
  rows("setupRows", [
    ["Open image","open"], ["Reject load","refused"], ["Move 33 KiB","move33"],
    ["Load VM","addVM"], ["First VM block","firstVM"], ["Move 37 KiB","move37"],
    ["Move 63 KiB","move63"], ["Rebind only","fixups"],
  ].map(([label, stage]) => [label,number(stage),number(stage,"r36p")]));
  rows("voiceRows", algos.map(name => [name,number("N" + name),number("V" + name)]));
}
get("reads").onchange = get("percentile").onchange = timing;
timing();
