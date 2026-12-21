"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { execFileSync } = require("node:child_process");
const load = require("../build/model.js");
const names = ["discover", "band", "unplug", "twins", "capacity", "seventh"];
const native = execFileSync(path.join(__dirname, "../build/r79/replay"), { encoding: "utf8" })
  .trim()
  .split("\n")
  .map((line) => JSON.parse(line));

load()
  .then((m) => {
    const wasm = m.cwrap("hubRun", "string", ["string", "number", "number", "number", "string"]);
    const run = (op, a = 0, b = 0, c = 0, data = "") => JSON.parse(wasm(op, a, b, c, data));
    let rows = 0;
    for (const [i, name] of names.entries()) {
      const s = run("scene", i);
      const end = run("release");
      assert.deepEqual(s, native[i * 2]);
      assert.deepEqual(end, native[i * 2 + 1]);
      assert.equal(end.devices, s.devices);
      for (const field of [
        "streams",
        "pipes",
        "midiInterfaces",
        "bufferBytes",
        "bytesPerMs",
        "periodicNs",
        "panel",
      ])
        assert.equal(end[field], 0);
      const events = s.events.concat(end.events);
      const baseline = events.map((e) => JSON.stringify(e)).join("\n") + "\n";
      const file = path.join(__dirname, "results", name + ".jsonl");
      if (process.argv[2] === "--save") fs.writeFileSync(file, baseline);
      else assert.equal(fs.readFileSync(file, "utf8"), baseline);
      rows += events.length;
    }
    const [discovery, , band, , loss, , twins, , full, , seventh] = native;
    assert.equal(discovery.descriptorBytes, 834);
    assert.deepEqual(
      discovery.ports.slice(0, 4).map((n) => n.options.length),
      [2, 1, 3, 7],
    );
    assert.deepEqual(
      [band.streams, band.bufferBytes, band.bytesPerMs, band.periodicNs],
      [5, 5376, 580, 468252],
    );
    const witness = loss.events
      .filter((e) => e.op === "advance")
      .map((e) => e.active.find((a) => a.kind === "Audio IN"));
    assert.deepEqual(
      witness.map((s) => s.units),
      [12000, 24000, 36000],
    );
    assert.equal(new Set(witness.map((s) => s.lease)).size, 1);
    assert.equal(loss.stale, 1);
    assert.equal(loss.bufferBytes, 3840);
    assert.ok(loss.ports[0].options.every((o) => o.lease === 0));
    assert.deepEqual(
      twins.events.filter((e) => e.op === "plug").map((e) => e.path),
      [2, 3, 260, 3, 2],
    );
    assert.equal(twins.ports[3].options[6].units, 24000);
    assert.equal(twins.ports[0].options[0].lease, 0);
    assert.equal(twins.ports[1].options[0].units, 25);
    assert.equal(full.events.at(-1).result, "Periodic budget exceeded");
    assert.deepEqual(full.events.at(-1).active, full.events.at(-2).active);
    assert.equal(seventh.events.at(-1).result, "Six devices attached");

    // Partial failure, explicit retry, then a late callback on a reused socket.
    const scene = run("scene", 4);
    const old = scene.ports[1].options[6].lease;
    run("close", old);
    assert.equal(run("open", scene.ports[0].epoch, 1).bytesPerMs, 800);
    assert.equal(run("late").stale, 1);
    assert.equal(run("limit", 1).packetLimit, 1023);
    run("release");
    assert.equal(run("limit", 1).packetLimit, 64);
    assert.equal(run("open", scene.ports[0].epoch, 1).events[0].result, "64 B packet limit");
    assert.equal(run("open", scene.ports[1].epoch, 0).streams, 1);

    const first = run("scene", 1);
    const second = run("plug", 5, 2);
    assert.equal(run("open", second.ports[5].epoch, 2).events[0].result, "Another APC owns feedback");
    for (const color of [21, 0]) {
      const reply = run("pad", first.panel).events;
      assert.deepEqual(
        reply.map((e) => e.op),
        ["pad", "LED"],
      );
      assert.deepEqual(reply[1].ledPacket, [25, 150, 0, color]);
      assert.equal(reply[1].epoch, first.ports[2].epoch);
    }
    run("unplug", first.ports[2].epoch);
    const next = run("open", second.ports[5].epoch, 2);
    assert.ok(next.panel && next.panel !== first.panel);
    assert.equal(run("pad", first.panel).events[0].result, "Stale handle");
    console.log(
      "Six native/WASM replays match,",
      rows,
      "reference events, isolated retries and APC ownership passed.",
    );
  })
  .catch((e) => {
    console.error(e);
    process.exitCode = 1;
  });
