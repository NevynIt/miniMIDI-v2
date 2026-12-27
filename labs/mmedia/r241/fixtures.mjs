import { instruments } from "../r134/originals.js";
import { writeFileSync } from "node:fs";
const f = instruments();
for (const path of ["Light.sf2", "Wood.dspreset", "Waves/Wood.wav"])
  writeFileSync(process.argv[2] + "/" + path.split("/").pop(), f[path]);
