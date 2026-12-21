import { readFileSync, mkdirSync, writeFileSync, lstatSync } from "node:fs";
import { join, dirname } from "node:path";
import { pathToFileURL } from "node:url";
import { makeFiles, manifest, pageFile, openInstrument } from "./instrument.js";
const source = (path) => readFileSync(new URL(path, import.meta.url), "utf8");

export async function bundle() {
  return makeFiles({
    setup: source("setup.lua"),
    apc: source("apc.json"),
    presets: source("presets.json"),
    state: source("state.json"),
    dsp: source("../../dsp-vm/studio/ember.dsp"),
    license: source("../LICENSE"),
    rich: source("rich.html"),
  });
}
export function local(root) {
  return async (path) => {
    let current = root;
    const parts = path.split("/");
    for (const [i, part] of parts.entries()) {
      current = join(current, part);
      const s = lstatSync(current, { throwIfNoEntry: false });
      if (!s) return null;
      if (
        s.isSymbolicLink() ||
        (i === parts.length - 1
          ? !s.isFile() || s.size > 65536
          : !s.isDirectory())
      )
        throw Error("Unsupported file " + path);
    }
    return readFileSync(current);
  };
}
export function write(root, files) {
  mkdirSync(root);
  for (const [name, data] of files) {
    mkdirSync(dirname(join(root, name)), { recursive: true });
    writeFileSync(join(root, name), data, { flag: "wx" });
  }
}
if (
  process.argv[1] &&
  pathToFileURL(process.argv[1]).href === import.meta.url
) {
  const [, , command, root] = process.argv;
  if (!["full", "minimal", "verify"].includes(command) || !root)
    throw Error("Use node r90/pack.mjs full|minimal|verify <directory>");
  if (command !== "verify") {
    const files = await bundle();
    if (command === "minimal") files.delete(pageFile);
    write(root, files);
  }
  const unit = await openInstrument(local(root), JSON.parse(source(manifest)));
  console.log(unit.fallback || "Card editor", unit.snapshot());
}
