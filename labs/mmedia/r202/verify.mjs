import { samples } from "./zip.mjs";
import { frames } from "../r193/sampler.mjs";
import { readFileSync } from "node:fs";
import { createHash } from "node:crypto";
import assert from "node:assert/strict";
const [dir, refs] = process.argv.slice(2);
for (const name of ["Tracks.zip", "Rhythm.zip"]) {
  const data = readFileSync(dir + "/" + name);
  const expected = new Map(
    JSON.parse(readFileSync(refs + "/" + name + ".json"))
      .filter((x) => x.kind === "wav")
      .map((x) => [x.path, x]),
  );
  const list = await samples(new Blob([data]));
  for (const f of list) {
    const bytes = new Uint8Array(await f.arrayBuffer()),
      r = expected.get(f.webkitRelativePath);
    assert.equal(frames(bytes, bytes.length), r.frames);
    assert.equal(createHash("sha256").update(bytes).digest("hex"), r.sha256);
    expected.delete(f.webkitRelativePath);
  }
  assert.equal(expected.size, 0);
  console.log(
    name,
    list.length,
    "WAVs matched R187 by full path, frames and SHA256",
  );
  await assert.rejects(samples(new Blob([data.subarray(0, -1)])));
  let index = data.readUInt32LE(data.length - 6);
  while (true) {
    const path = data.toString(
      "utf8",
      index + 46,
      index + 46 + data.readUInt16LE(index + 28),
    );
    if (path === list[0].webkitRelativePath) break;
    index +=
      46 +
      data.readUInt16LE(index + 28) +
      data.readUInt16LE(index + 30) +
      data.readUInt16LE(index + 32);
  }
  data[index + 16] ^= 1;
  const damaged = await samples(new Blob([data]));
  await assert.rejects(damaged[0].arrayBuffer(), /integrity/);
}
await assert.rejects(samples({ size: 256 * 1024 * 1024 + 1 }), /256/);
console.log("PASS truncated, bad CRC and oversize checks");
