import { host, volume } from "./host.js";
import { instruments } from "../r134/originals.js";
export function originals() {
  const files = new Map(Object.entries(instruments())),
    h = host(volume(files));
  files.set("TIDE.WAV", h.fixture(0));
  files.set("Tide.dspreset", h.fixture(1));
  return files;
}
