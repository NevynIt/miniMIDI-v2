// R31 on a deterministic, silent clock. One 40 ms interval is 30 blocks.
const assert = require("node:assert/strict");
const stock = require("../web/surfaces/stock.js");
for (const name of ["session", "files", "controller", "pages"])
  require("../web/surfaces/" + name + ".js");
const ports = { keybed: 0, panel: 1, feedback: 1 };
const intervalMs = 40;

async function start(trace) {
  // Emscripten replaces lazy exports on its own object at first use.
  // Intercept on a separate adapter so every edge stays visible.
  const source = await stock();
  const m = trace ? Object.create(source) : source;
  if (trace) {
    trace.commands.push("-1 0 0 0");
    const apply = m._fileEvent;
    m._fileEvent = (...args) => {
      apply(...args);
      trace.commands.push(args.join(" "));
      const address = m._filePixels();
      trace.frames.push(
        Buffer.from(Array.from({ length: 13 }, (_, i) => m._fileField(i))),
        Buffer.from(m.HEAPU8.subarray(address, address + 1024))
      );
    };
  }
  const session = await createSurfaceSession(async () => m);
  const pages = [...ApcPages.defaults];
  pages[1] = [ApcPages.steps, ApcPages.lanes];
  const actions = [],
    events = [],
    checkpoints = [],
    lamps = new Map();
  let time = 0;
  const surface = ApcSurface.create({
    ...session,
    pages,
    ports,
    now: () => time,
    feedback(id, bytes) {
      assert.equal(id, ports.feedback);
      lamps.set(bytes[1], bytes);
    },
    dispatch(a) {
      actions.push(a);
      return session.dispatch(a);
    },
  });
  const state = session.files.snapshot;
  function send(portId, bytes) {
    events.push({ atMs: time, portId, bytes });
    assert.equal(surface.input(portId, bytes, time), true);
    session.render(30);
    time += intervalMs;
    surface.refresh();
  }
  const down = (n, p = 1) => send(p, [144, n, 100]);
  const up = (n, p = 1) => send(p, [128, n, 0]);
  const tap = (...notes) =>
    notes.forEach((n) => {
      down(n);
      up(n);
    });
  const cc = (n, v, p = 1) => send(p, [176, n, v]);
  const launches = () => actions.filter((a) => a.type === "launch").length;
  const keys = () => actions.filter((a) => a.type === "midi").map((a) => [a.portId, ...a.bytes]);
  function check(label, withLights = false) {
    const f = state(),
      s = session.read(),
      page = surface.view();
    const item = {
      label,
      after: events.length,
      page: page.titles[page.index],
      mode: f.mode,
      draft: f.draft,
      cursor: f.cursor,
      oled: f.lines,
      writes: f.writes,
      bootChanges: f.marks,
      entries: f.entries.map((e) => [e.name, e.revision]),
      boot: f.entries[f.boot]?.name,
      sceneLaunches: launches(),
      keyEvents: s.sent[0],
      dropped: s.dropped,
    };
    if (withLights)
      item.feedback = Array.from(lamps.values()).filter((b) => b[1] < 40 || (b[1] >= 64 && b[1] <= 71));
    checkpoints.push(item);
    return item;
  }
  return {
    surface,
    session,
    actions,
    events,
    checkpoints,
    state,
    send,
    down,
    up,
    tap,
    cc,
    keys,
    launches,
    check,
  };
}
module.exports = { start, ports, intervalMs };
