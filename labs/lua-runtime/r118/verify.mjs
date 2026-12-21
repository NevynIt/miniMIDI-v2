import { MusicClient } from "./client.mjs";
import { spawn } from "node:child_process";
import { createInterface } from "node:readline";
import assert from "node:assert/strict";
import { writeFileSync } from "node:fs";

const trace = [];
const events = [];
const title = (name, x) => events.push(name + " " + JSON.stringify(x));
export function native() {
  const child = spawn("build-r118/example", [], { stdio: ["pipe", "pipe", "inherit"] });
  const lines = createInterface({ input: child.stdout })[Symbol.asyncIterator]();
  return {
    async exchange(tx) {
      child.stdin.write(tx);
      const got = await lines.next();
      assert(!got.done);
      return got.value + "\n";
    },
    close() {
      child.stdin.end();
    },
  };
}
async function run(drop) {
  const port = native();
  const wires = [];
  const clock = async (n) => {
    const line = await port.exchange("@" + n + "\n");
    if (drop) trace.push("@" + n + "  " + line.trim());
    const [block, on, off, frame, key, pcm, drops] = line.trim().split(" ");
    assert.equal(+drops, 0);
    return { block: +block, on: +on, off: +off, frame: +frame, key: +key, pcm };
  };
  const client = new MusicClient(async (tx) => {
    const rx = await port.exchange(tx);
    wires.push(tx);
    const lost = drop && tx[2] === "C";
    if (drop) trace.push("> " + tx.trim(), (lost ? "x " : "< ") + rx.trim());
    if (lost) throw Error("reply lost");
    return rx;
  });
  try {
    const h = await client.hello();
    assert.equal(h.bpm, 120);
    const reed = await client.read(2);
    assert.equal(reed.name, "Reed");
    const a = await client.phrase(2);
    assert.equal(a.cells[48], 72);
    const transition = await clock(3200);
    assert.equal(transition.key, 72);
    assert.equal(transition.frame, 144000);
    a.cells[48] = 69;
    if (drop) {
      title("Discover", h);
      title("Read", reed);
      title("Before", transition);
      await assert.rejects(client.upload(2, 0, a.cells, a.revision, 4000), /reply lost/);
      await clock("-");
    } else {
      assert.equal((await client.upload(2, 0, a.cells, a.revision, 4000)).status, "ready");
    }
    const before = await clock(799);
    if (drop) await clock("+");
    const pending = await client.reconcile();
    assert.equal(pending.status, "ready");
    assert.equal(pending.got.revision, 1);
    assert.equal(pending.got.cells[48], 72);
    const at = await clock(1);
    const result = await client.reconcile();
    assert.equal(result.status, "applied");
    assert.equal(result.receipt.at, 4000);
    assert.equal(result.receipt.applied, 1);
    assert.equal(result.got.revision, 2);
    assert.deepEqual(result.got.cells, a.cells);
    assert.equal(wires.filter((tx) => tx[2] === "C").length, 1);
    const take1 = await clock(4000),
      take2 = await clock(4000);
    for (const [i, take] of [take1, take2].entries()) {
      assert.equal(take.key, 69);
      assert.equal(take.frame, 336000 + i * 192000);
      assert.equal(take.on, 8 + i * 4);
      assert.equal(take.off, take.on);
    }
    if (drop) {
      title("Pending", pending.receipt);
      title("Recovered", result.receipt);
      title("Pass 1", take1);
      title("Pass 2", take2);
    }
    const state = await client.read(2);
    assert.equal((await client.set(2, "tone", 112, state.revision)).status, "applied");
    assert.equal((await client.read(2)).tone, 112);
    await assert.rejects(client.set(2, "tone", 42, state.revision), /stale/);
    const initial = await client.graph();
    assert.equal((await client.place(1, initial, 12100)).status, "waiting");
    await clock(99);
    assert.equal((await client.graph()).eligible, 0);
    await clock(1);
    const g = await client.graph();
    assert.equal(g.eligible, 4);
    assert.equal(g.room, 1);
    assert.equal(g.at, 12100);
    await clock("v1"); // withhold Charlie's vote
    await client.place(0, g, 12200);
    await clock(100);
    const failed = await client.graph();
    assert.equal(failed.status, "missing");
    assert.equal(failed.room, 1);
    assert.equal(failed.fault, 4);
    if (drop) {
      title("Long room", g);
      title("Short room refused", failed);
    }
    return [transition, before, at, take1, take2];
  } finally {
    port.close();
  }
}
const clean = await run(false);
assert.deepEqual(await run(true), clean);
for (const [file, data] of [
  ["transcript", trace],
  ["events", events],
])
  writeFileSync("build-r118/" + file + ".txt", data.join("\n") + "\n");
console.log(events.join("\n"));
console.log("Clean and dropped reply runs match. One commit. Two passes. No resubmission.");

// Lose the applied decision itself. No panel, client or Lua work during either repeat.
const cold = native(),
  silent = [];
try {
  let lose = false;
  const author = new MusicClient(async (tx) => {
    const rx = await cold.exchange(tx);
    if (lose && tx[2] === "R") {
      silent.push("x " + rx.trim());
      throw Error("applied receipt lost");
    }
    return rx;
  });
  const start = await author.hello();
  const draft = await author.phrase(2);
  draft.cells[48] = 69;
  assert.equal((await author.upload(2, 0, draft.cells, start.revision, 4000)).status, "ready");
  await cold.exchange("@4000\n");
  lose = true;
  await assert.rejects(author.receipt(), /applied receipt lost/);
  await cold.exchange("@-\n");
  for (const reference of clean.slice(-2)) {
    const state = (await cold.exchange("@4000\n")).trim();
    assert.equal(
      state,
      [reference.block, reference.on, reference.off, reference.frame, reference.key, reference.pcm, 0].join(
        " ",
      ),
    );
    silent.push("Detached " + state);
  }
  await cold.exchange("@+\n");
  const reads = [];
  const newcomer = new MusicClient((tx) => {
    reads.push(tx[2]);
    return cold.exchange(tx);
  });
  const proof = await newcomer.reconcile(author.pending);
  assert.deepEqual(reads, ["H", "R", "Q"]);
  assert.equal(proof.status, "applied");
  assert.equal(proof.receipt.applied, 1);
  assert.equal(proof.receipt.at, 4000);
  assert.equal(proof.receipt.block, 12000);
  silent.push("Rejoin H R Q " + JSON.stringify(proof.receipt));
  assert.equal((await newcomer.reconcile({ ...author.pending, boot: 302 })).status, "unknown");
  console.log("Lost applied receipt. No client for 8000 blocks. Read-only reconnect confirmed one publish.");
  writeFileSync("build-r118/detached.txt", silent.join("\n") + "\n");
} finally {
  cold.close();
}
