// Only the original loose example. Create in a fresh staging directory.
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { createHash } from "node:crypto";
import { labExample } from "./originals.js";
const root = process.argv[2];
if (!root) throw Error("Use node r134/fallback.mjs NEW_LOCAL_DIRECTORY");
const files = labExample(readFileSync(new URL("../LICENSE", import.meta.url)));
mkdirSync(root);
mkdirSync(join(root, "Waves"));
let sums = "";
for (const [path, data] of Object.entries(files)) {
  writeFileSync(join(root, path), data, { flag: "wx" });
  sums += createHash("sha256").update(data).digest("hex") + "  " + path + "\n";
}
writeFileSync(join(root, "SHA256SUMS"), sums, { flag: "wx" });
