// Only the original loose example. Create in a fresh staging directory.
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { createHash } from "node:crypto";
import { instruments } from "./originals.js";
const root = process.argv[2];
if (!root) throw Error("Use node r134/fallback.mjs NEW_LOCAL_DIRECTORY");
const files = instruments();
delete files["Light.sf2"];
files["LICENSE.txt"] = readFileSync(new URL("../LICENSE", import.meta.url));
files["README.txt"] = Buffer.from(
  "miniMIDI mMedia R134 lab example. Original generated instruments under MIT.\nWood and Switch are short. Play Switch across B3 and C4, above and below velocity 80.\nDusk is a 3.5 second tail at middle C. Hold Lantern at A3 with a pedal and vary velocity around 72.\n",
);
mkdirSync(root);
mkdirSync(join(root, "Waves"));
let sums = "";
for (const [path, data] of Object.entries(files)) {
  writeFileSync(join(root, path), data, { flag: "wx" });
  sums += createHash("sha256").update(data).digest("hex") + "  " + path + "\n";
}
writeFileSync(join(root, "SHA256SUMS"), sums, { flag: "wx" });
