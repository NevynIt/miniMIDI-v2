import { portable } from "./portable.mjs";
import { check } from "./sampler.mjs";
import fs from "node:fs";
import path from "node:path";
const [, , root, preset, dest, ordinal = "0", key = "60", velocity = "99"] =
  process.argv;
check(
  root && preset && dest,
  "Supply a local source directory, relative preset path and new output directory",
);
const files = new Map();
let remaining = 128 * 1024 * 1024,
  entries = 0;
function visit(name, depth) {
  const item = path.join(root, name),
    s = fs.lstatSync(item);
  check(
    depth < 16 && ++entries <= 4096 && !s.isSymbolicLink(),
    "unsafe or oversized selection",
  );
  if (s.isDirectory())
    for (const child of fs.readdirSync(item))
      visit(name ? name + "/" + child : child, depth + 1);
  else {
    check(s.isFile() && (remaining -= s.size) >= 0, "unsupported or too large");
    files.set(name, new Uint8Array(fs.readFileSync(item)));
  }
}
visit("", 0);
check(
  [ordinal, key, velocity].every((x) => /^\d+$/.test(x)) &&
    +ordinal <= 65535 &&
    +key <= 127 &&
    +velocity <= 127 &&
    +velocity > 0,
);
const kit = portable(files, preset, +ordinal, +key, +velocity);
console.log(kit.loss);
fs.mkdirSync(dest);
for (const [name, data] of [...kit.prepared, ["Take.wav", kit.recording]]) {
  check(!path.isAbsolute(name) && !name.split(/[\\/]/).includes(".."));
  const target = path.join(dest, name);
  fs.mkdirSync(path.dirname(target), { recursive: true });
  fs.writeFileSync(target, data, { flag: "wx" });
}
