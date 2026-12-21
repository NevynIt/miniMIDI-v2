// Fixed R90 reference package. Only the state is writable. Bind the DSP and
// expose an editor after the whole candidate passes preflight.
import { originals } from "../r46/originals.js";
import { prepare, fingerprint, reopen } from "../src/indexer.js";
import { controls, ember } from "./generated.js";
import { sampler } from "../r46/render.js";
import { fill } from "../src/sampler.js";
import events from "../r46/events.json" with { type: "json" };
const decode = (b64) => Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));
const json = (x) => JSON.stringify(x) + "\n";
const text = (data) => new TextDecoder("utf-8", { fatal: true }).decode(data);
const encode = (data) =>
  typeof data === "string" ? new TextEncoder().encode(data) : data;
const checksum = async (data) =>
  (await fingerprint(new Blob([data]))).toString(16).padStart(8, "0");

export const keys = ["heat", "tone", "level"];
export const cardFile = "state.json";
export const pageFile = "EDITOR.HTM";
export const manifest = "manifest.json";
const sound = "Keys/Reed.sf2";

export async function makeFiles({
  setup,
  apc,
  presets,
  state,
  dsp,
  license,
  rich,
}) {
  const sf = originals()[sound];
  const index = await prepare(
    new Map([[sound, new File([sf], "Reed.sf2")]]),
    sound,
  );
  const files = new Map(),
    assets = {};
  async function add(role, path, data) {
    const bytes = encode(data);
    files.set(path, bytes);
    assets[role] = { path, bytes: bytes.length, crc32: await checksum(bytes) };
  }
  await add("sample", sound, sf);
  await add("index", "REED.MMI", index.bytes);
  await add("source", "EMBER.DSP", dsp);
  await add("effect", "EMBER.DVM", decode(ember));
  await add("setup", "setup.lua", setup);
  await add("layout", "apc.json", apc);
  await add("presets", "presets.json", presets);
  await add("license", "LICENSE.txt", license);
  await add(
    "editor",
    pageFile,
    rich.replace("__PRESETS__", presets).replace("__STATE__", state),
  );
  assets.editor.optional = true;
  const header = {
    format: "miniMIDI.instrument",
    version: 1,
    id: "reed",
    bank: 0,
    program: 0,
    state: cardFile,
    assets,
  };
  files.set(manifest, encode(JSON.stringify(header, null, 2) + "\n"));
  files.set(cardFile, encode(state));
  return files;
}

const safe = (path) =>
  typeof path === "string" &&
  path.length <= 80 &&
  path
    .split("/")
    .every((p) => /^[a-zA-Z0-9][a-zA-Z0-9_.-]*$/.test(p) && !p.endsWith("."));
function check(ok, msg) {
  if (!ok) throw Error(msg);
}
function stateValues(state) {
  check(
    state?.id === "reed" && state.version === 1,
    "Unknown state version or instrument",
  );
  const values = keys.map((k) => state[k]);
  check(
    values.every((v) => Number.isInteger(v) && v >= 0 && v <= 127) &&
      Number.isInteger(state.revision) &&
      state.revision >= 1 &&
      state.revision <= 2147483647,
    "Invalid parameter state",
  );
  return values;
}
export async function openInstrument(read, reference) {
  const raw = await read(manifest);
  check(raw && raw.length < 4096, "Missing or oversized manifest");
  const h = JSON.parse(text(raw));
  check(
    h?.format === reference.format && h.version === 1 && h.id === "reed",
    "Unsupported package version or identity",
  );
  check(
    h.bank === 0 && h.program === 0 && h.state === cardFile,
    "Wrong program or state path",
  );
  check(
    Object.keys(h.assets || {}).length === Object.keys(reference.assets).length,
    "Unexpected asset count",
  );
  // Check all declared paths before resolving any of them, including the optional page.
  for (const [role, expected] of Object.entries(reference.assets)) {
    const asset = h.assets[role];
    check(
      safe(asset?.path) && asset.path === expected.path,
      "Invalid relative path for " + role,
    );
    check(
      asset.bytes === expected.bytes &&
        asset.crc32 === expected.crc32 &&
        asset.optional === expected.optional,
      "Wrong reference for " + role,
    );
  }
  const bytes = {};
  let fallback = "";
  for (const [role, { path, bytes: size, crc32, optional }] of Object.entries(
    reference.assets,
  )) {
    const data = await read(path);
    if (!data || data.length !== size || (await checksum(data)) !== crc32) {
      const problem = (data ? "Changed " : "Missing ") + path;
      if (optional) {
        fallback = problem;
        continue;
      }
      throw Error(problem);
    }
    bytes[role] = data;
  }
  const saved = await read(cardFile);
  check(saved && saved.length <= 512, "Missing or oversized state");
  const state = JSON.parse(text(saved));
  const pack = await reopen(
    bytes.index,
    new Map([[sound, new File([bytes.sample], "Reed.sf2")]]),
  );
  const vm = (await WebAssembly.instantiate(decode(controls))).instance.exports;
  check(vm.restore(state.revision, ...stateValues(state)), "Invalid state");
  const layout = JSON.parse(text(bytes.layout)),
    presets = JSON.parse(text(bytes.presets));
  const snapshot = () => ({
    id: "reed",
    version: 1,
    revision: vm.revision(),
    heat: vm.value(0),
    tone: vm.value(1),
    level: vm.value(2),
  });
  return {
    fallback,
    page: bytes.editor ? text(bytes.editor) : null,
    pack,
    layout,
    presets,
    snapshot,
    save: () => encode(json(snapshot())),
    edit(message) {
      const s = snapshot();
      if (!message || message.rev !== s.revision) return false;
      const patch = Number.isInteger(message.preset)
        ? presets[message.preset]
        : keys.includes(message.key)
          ? { [message.key]: message.value }
          : null;
      if (!patch) return false;
      const values = keys.map((k) => (k in patch ? patch[k] : s[k]));
      return (
        values.every((v) => Number.isInteger(v) && v >= 0 && v <= 127) &&
        !!vm.change(s.revision, ...values)
      );
    },
    panel(cable, status, cc, data) {
      return (
        [cable, status, cc, data].every(
          (n) => Number.isInteger(n) && n >= 0 && n <= 255,
        ) && !!vm.turn(cable, status, cc, data)
      );
    },
  };
}

// A repeatable, silent two-bar digital probe from track 0 of NIGHT 8.
// The R46 browser VM contains the compiled Ember stages. Native loads EMBER.DVM.
export async function probe(instrument) {
  const state = instrument.snapshot();
  const vm = await sampler(instrument.pack);
  for (const { key, effectCC } of instrument.layout.knobs)
    vm.send(176, effectCC, state[key]);
  const rows = events.filter((e) => e[1] === 0 && e[0] < 184320);
  const pcm = new Int16Array(184320);
  let row = 0,
    peak = 0;
  for (let f = 0; f < pcm.length; f += 64) {
    while (row < rows.length && rows[row][0] === f) {
      const [, , status, a, b] = rows[row++];
      vm.send(status, a, b);
    }
    await fill(vm, instrument.pack);
    const left = new Int16Array(vm.memory.buffer, vm.render(true), 64);
    const right = new Int16Array(vm.memory.buffer, vm.right(), 64);
    for (let i = 0; i < 64; i++) {
      check(left[i] === right[i], "Channel mismatch");
      peak = Math.max(peak, Math.abs(left[i]));
    }
    pcm.set(left, f);
  }
  const counts = new Uint32Array(vm.memory.buffer, vm.counts(), 9);
  check(
    row === rows.length &&
      counts[1] === 8 &&
      !counts[3] &&
      !counts[4] &&
      !counts[5] &&
      !counts[6] &&
      !counts[8] &&
      !vm.active(),
    "Incomplete render",
  );
  return { state, pcm, peak, crc32: await checksum(pcm) };
}
