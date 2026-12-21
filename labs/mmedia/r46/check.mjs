import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import {
  mkdtempSync,
  writeFileSync,
  readFileSync,
  rmSync,
  cpSync,
  renameSync,
  mkdirSync,
} from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { readPack, writePack } from "./pack.mjs";
import { verify } from "./project.js";
import { render, sampler } from "./render.js";
import { fill } from "../src/sampler.js";
import { reopen } from "../src/indexer.js";

const digest = (pcm) => createHash("sha256").update(pcm).digest("hex");
const sandbox = mkdtempSync(join(tmpdir(), "mmedia-r46-"));
const original = join(sandbox, "NIGHT 8");
const moved = join(sandbox, "new root", "take 1");
const saved = join(sandbox, "new root", "JAZZ 90");

async function recall(root) {
  const performance = await verify(readPack(root));
  const { project, events } = performance;
  if (process.argv[2]) {
    const luaTest = fileURLToPath(new URL("check.lua", import.meta.url));
    execFileSync(
      process.argv[2],
      [
        luaTest,
        project.setup,
        project.index,
        project.mix.insert,
        project.settings.keys2,
        project.song.path,
        String(project.song.tempoMilliBpm / 1000),
      ],
      { cwd: root },
    );
  }
  assert.equal(project.settings.playOnLoad, false);
  assert.equal(project.settings.armOnLoad, false);
  assert.deepEqual(
    events.slice(1, 4),
    [50, 53, 57].map((key) => [11520, 0, 144, key, 74]),
  );
  const held = new Set(),
    counts = [0, 0, 0];
  let selected = -1;
  for (const [frame, track, status, key] of events) {
    const route = project.routes[track];
    assert.equal(route.track, track);
    assert.equal(route.channel, status & 15);
    assert(frame < project.song.endFrameExclusive && frame % 64 === 0);
    if ((status & 240) === 192) selected = key;
    else if ((status & 240) === 144) {
      assert.equal(selected, route.program);
      assert(!held.has(key));
      held.add(key);
      ++counts[track];
    } else {
      assert.equal(status & 240, 128);
      assert(held.delete(key));
    }
  }
  assert.deepEqual(counts, [32, 32, 58]);
  assert.equal(held.size, 0);
  const { pcm, blocks, attacks, peakVoices } = await render(performance);
  assert.equal(blocks, 11520);
  assert.equal(attacks, 122);
  assert.equal(peakVoices, 5);
  if (process.argv[3]) {
    const native = execFileSync(
      process.argv[3],
      [project.song.path, project.index],
      {
        cwd: root,
        maxBuffer: 2 * 1024 * 1024,
      },
    );
    for (const channel of pcm)
      assert(native.equals(Buffer.from(channel.buffer)));
  }
  for (const channel of pcm) {
    assert.equal(
      channel.findIndex((n) => n),
      11530,
    );
    assert.equal(
      digest(channel),
      "104d387fbc025ba55ab19858d317c6deb0e2fc9a0259c2eaac3f149ce7d84625",
    );
  }
  console.log(
    project.name,
    "·",
    events.length,
    "MIDI events ·",
    counts.join("/"),
    "attacks ·",
    blocks,
    "blocks · PCM16",
    digest(pcm[0]),
  );
  return { project, pcm };
}

async function drumCheck({ pack, project }) {
  const vm = await sampler(pack);
  vm.send(192, project.kit.program, 0);
  for (const [index, pad] of project.kit.pads.entries()) {
    let peak = 0;
    for (const velocity of project.kit.velocities) {
      vm.send(144, pad.key, velocity);
      assert.equal(vm.region(), index + 2);
      let amplitude = 0;
      for (let i = 0; i < 24; i++) {
        await fill(vm, pack);
        const ptr = vm.render(0);
        const left = new Int16Array(vm.memory.buffer, ptr, 64);
        for (const value of left)
          amplitude = Math.max(amplitude, Math.abs(value));
      }
      assert(amplitude > peak, pad.name);
      peak = amplitude;
      vm.send(176, 120, 0);
    }
  }
  console.log("Pocket · 8 drum regions × 4 increasing velocity peaks");
}

try {
  await writePack(original);
  await assert.rejects(writePack(original), { code: "EEXIST" });
  const before = await recall(original);
  mkdirSync(join(sandbox, "new root"));
  renameSync(original, moved);
  const after = await recall(moved);
  assert.deepEqual(after, before);
  cpSync(moved, saved, { recursive: true, errorOnExist: true, force: false });
  // Exercise recall from a writer which serializes the name first.
  const { name, ...contents } = before.project;
  assert.equal(name, "NIGHT 8");
  const copy = { name: "JAZZ 90", ...contents };
  writeFileSync(
    join(saved, "manifest.json"),
    JSON.stringify(copy, null, 2) + "\n",
  );
  const second = await recall(saved);
  assert.deepEqual(second.project, copy);
  assert.deepEqual(second.pcm, before.pcm);
  const good = await verify(readPack(moved));
  assert.deepEqual(good.project, before.project);
  await drumCheck(good);

  const kick = join(saved, "Kit/Hits/Kick.wav");
  const data = readFileSync(kick);
  data[128] ^= 1;
  writeFileSync(kick, data);
  const stale = readPack(saved);
  if (process.argv[3]) {
    assert.throws(
      () =>
        execFileSync(process.argv[3], [copy.song.path, copy.index], {
          cwd: saved,
        }),
      (e) => e.status === 2 && !e.stdout.length,
    );
  }
  assert.equal(data.length, 14156);
  await assert.rejects(verify(stale), /Changed file · Kit\/Hits\/Kick.wav/);
  // Bypass the outer manifest check so the MMI1 verification is tested separately.
  await assert.rejects(reopen(good.pack.bytes, stale), /Source changed/);
  stale.delete("Kit/Hits/Kick.wav");
  await assert.rejects(verify(stale), /Missing file/);
  await assert.rejects(
    reopen(good.pack.bytes, stale),
    /Missing or invalid asset/,
  );
  const broken = readPack(moved);
  broken.set(
    "manifest.json",
    new Blob([JSON.stringify({ ...copy, setup: "../setup.lua" })]),
  );
  await assert.rejects(verify(broken), /differs/);
  await verify(readPack(moved));
  console.log(
    "PASS · moved + Save As identical · equal-size bit flip and missing WAV rejected by manifest and MMI1 · escaped setup rejected · source intact",
  );
} finally {
  rmSync(sandbox, { recursive: true, force: true });
}
