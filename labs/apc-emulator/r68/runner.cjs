// The same host, C++ picker, R31 WASM session and R66 RAM catalog as map.html.
const assert = require("node:assert/strict");
const stock = require("../web/surfaces/stock.js");
for (const file of ["surfaces/session", "surfaces/files", "surfaces/pages", "map/views", "map/desk"])
  require("../web/" + file + ".js");
const ports = { keybed: 0, panel: 1, guest: 2, feedback: 1 };
const pad = (i) => (4 - (i >> 3)) * 8 + (i % 8);

async function start(trace, ids = ports) {
  let ms = 0,
    rendered = 0,
    peak = 0;
  const actions = [],
    events = [],
    checkpoints = [],
    lamps = new Map();
  if (trace) trace.push("-1");
  const desk = await createMapDesk({
    factory: stock,
    now: () => ms,
    ports: ids,
    action: (a) => actions.push(a),
    feedback(id, bytes) {
      assert.equal(id, ids.feedback);
      lamps.set(bytes[1], bytes);
    },
    audit: trace
      ? (op, v, t, f, s) => {
          if (op || f) trace.push([op, v, t, f, ...s].join(" "));
        }
      : null,
  });
  const v = desk.view;
  const ui = () => v().ui;
  const state = desk.read;
  function until(t) {
    assert.ok(t >= ms);
    // Exact 1 ms polling for this deterministic fixture. One audio block is
    // 64 frames at 48 kHz. This is a model, not an observed USB timeline.
    for (; ms < t; ) {
      ms++;
      const end = Math.floor((ms * 48) / 64);
      if (rendered < end) {
        const [l, r] = desk.session.render(1);
        rendered++;
        for (let i = 0; i < 64; i++) peak = Math.max(peak, Math.abs(l[i]), Math.abs(r[i]));
      }
      desk.tick();
    }
    desk.refresh();
  }
  const wait = (dt) => until(ms + dt);
  function run(e) {
    until(e.atMs);
    events.push(e);
    if (e.connect) desk.connect(e.connect, e.on);
    else if (e.option) desk.option(e.option, e.on);
    else if (e.cancel != null) desk.cancel(e.cancel);
    else if (e.blur) desk.releaseAll();
    else return desk.input(e.portId, e.bytes);
  }
  const event = (obj) => run({ atMs: ms, ...obj });
  const send = (portId, bytes) => event({ portId, bytes });
  const option = (option, on) => event({ option, on });
  const down = (n, id = ids.panel) => send(id, [144, n, id === ids.panel ? 127 : 95]);
  const up = (n, id = ids.panel) => send(id, [128, n, 0]);
  const pedal = (on, id = ids.keybed) => send(id, [176, 64, on ? 127 : 0]);
  const cc = (n, d) => send(ids.panel, [176, n, d & 127]);
  function tap(...notes) {
    for (const n of notes) {
      down(n);
      wait(4);
      up(n);
      wait(4);
    }
  }
  function chord(reverse = false, shiftUp = false, gap = 12) {
    const shift = (on) => (on ? down(98) : up(98));
    const second = (on) => (ui().cross ? pedal(on) : on ? down(86) : up(86));
    (reverse ? second : shift)(true);
    wait(gap);
    (reverse ? shift : second)(true);
    wait(8);
    (shiftUp ? shift : second)(false);
    wait(8);
    (shiftUp ? second : shift)(false);
    wait(4);
  }
  function page(i) {
    if (!ui().selecting) chord();
    assert.equal(ui().selecting, 1);
    tap(pad(i));
    assert.equal(ui().page, i);
  }
  const midi = () => actions.filter((a) => a.type === "midi").map((a) => [a.atMs, a.portId, ...a.bytes]);
  const count = (type) => actions.filter((a) => a.type === type).length;
  function checkpoint(label) {
    const u = ui(),
      s = state();
    const result = {
      label,
      after: events.length,
      atMs: ms,
      page: v().name,
      chooser: !!u.selecting,
      candidate: u.candidate,
      held: s.held,
      pedals: s.pedals,
      mode: u.mode,
      armed: u.armed,
      playing: s.playing,
      recording: s.recorder,
      dropped: s.dropped,
      writes: desk.session.files.snapshot().writes,
      launches: count("launch"),
      hits: count("hit"),
    };
    checkpoints.push(result);
    return result;
  }
  return {
    desk,
    actions,
    events,
    checkpoints,
    lamps,
    run,
    until,
    wait,
    event,
    send,
    option,
    down,
    up,
    pedal,
    cc,
    tap,
    chord,
    page,
    midi,
    count,
    checkpoint,
    v,
    ui,
    state,
    ms: () => ms,
    clearPeak: () => {
      peak = 0;
    },
    peak: () => peak,
  };
}
module.exports = { start, ports, pad };
