import { fileURLToPath } from "node:url";
import fs from "node:fs";
import { join } from "node:path";
import { frames, render, wav, check } from "./sampler.mjs";
export function source(path, stream) {
  const fd = fs.openSync(path, "r"),
    size = fs.fstatSync(fd).size;
  try {
    const h = Buffer.alloc(44);
    check(fs.readSync(fd, h, 0, 44, 0) === 44);
    const n = frames(h, size),
      buf = Buffer.alloc(stream ? 2048 : size - 44);
    let page = -1,
      count = 0;
    function load(pos) {
      const len = Math.min(buf.length, size - 44 - pos);
      check(fs.readSync(fd, buf, 0, len, 44 + pos) === len, "short read");
      page = pos;
      count++;
    }
    if (!stream) load(0);
    return {
      n,
      get(i) {
        check(i >= 0 && i < n);
        const pos = 2 * i;
        if (pos < page || page < 0 || pos >= page + buf.length)
          load(Math.floor(pos / 2048) * 2048);
        return buf.readInt16LE(pos - page);
      },
      stats() {
        return { reads: count, buffer: buf.length };
      },
      close() {
        fs.closeSync(fd);
      },
    };
  } catch (e) {
    fs.closeSync(fd);
    throw e;
  }
}
export function run(dir, plan, stream) {
  const bank = new Map(),
    start = performance.now();
  try {
    for (const e of plan.events) {
      const id = e.flip === undefined || e.flip === 255 ? e.slot : e.flip;
      check(Number.isInteger(id) && id >= 0 && id < 128);
      if (!bank.has(id)) bank.set(id, source(join(dir, id + ".wav"), stream));
    }
    const { record, tail } = render(bank, plan.events, plan.frames);
    return {
      bytes: wav(record),
      metrics: {
        ms: performance.now() - start,
        tail,
        sources: Array.from(bank.values(), (s) => s.stats()),
      },
    };
  } finally {
    for (const s of bank.values()) s.close();
  }
}
if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const [, , dir, recipe, out] = process.argv;
  const { bytes, metrics } = run(
    dir,
    JSON.parse(fs.readFileSync(recipe)),
    true,
  );
  fs.writeFileSync(out, bytes, { flag: "wx" });
  console.log(JSON.stringify(metrics));
}
