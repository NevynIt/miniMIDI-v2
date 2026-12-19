// Real stock host, no browser scheduling or mic input in the speaker path.
const readline = require("node:readline");
const fs = require("node:fs");
const stock = require("../web/surfaces/stock.js");
for (const name of ["session", "controller", "pages"]) require("../web/surfaces/" + name + ".js");

async function create() {
  const host = await createSurfaceSession(stock);
  const pages = [...ApcPages.defaults];
  pages[1] = [ApcPages.steps, ApcPages.lanes];
  const feedback = [],
    actions = [];
  const surface = ApcSurface.create({
    ...host,
    pages,
    feedback(id, b) {
      if (id !== 1) throw Error("Feedback cable mismatch");
      feedback.push(b);
    },
    dispatch(a) {
      actions.push(a);
      return host.dispatch(a);
    },
  });
  let last = -1,
    dc = 0,
    previous = 0;
  const stereo = Buffer.alloc(384 * 4);
  return function processFrame(inputs) {
    for (const [id, ...m] of inputs) surface.input(id, m);
    const [l, r] = host.render(6);
    const view = surface.refresh(),
      s = view.state;
    const hit = actions.some((a) => a.type === "midi" && a.bytes[0] === 144 && a.bytes[2] > 0);
    const step = s.playing ? s.step : -1;
    const attack = hit || (step >= 0 && step !== last);
    last = step;
    const pcm = Buffer.alloc(64);
    for (let i = 0; i < 64; i++) {
      let down = 0;
      for (let j = 6 * i; j < 6 * i + 6; j++) {
        const f = (v) => Math.round(Math.max(-1, Math.min(1, v)) * 32767);
        stereo.writeInt16LE(f(l[j]), 4 * j);
        stereo.writeInt16LE(f(r[j]), 4 * j + 2);
        down += (l[j] + r[j]) / 12;
      }
      // Remove low-frequency content and gently limit the mono preview.
      dc = 0.87 * dc + down - previous;
      previous = down;
      pcm[i] = 127 + Math.round(127 * Math.tanh(dc * 9));
    }
    return {
      attack,
      pcm: pcm.toString("base64"),
      master: s.strips[7].level,
      playing: s.playing,
      dropped: s.dropped,
      page: view.titles[view.index],
      feedback: feedback.splice(0),
      actions: actions.splice(0),
      stereo,
    };
  };
}

(async () => {
  let mix = await create();
  for (let i = 0; i < 200; i++) mix(i === 2 ? [[0, 144, 60, 100]] : i === 40 ? [[0, 128, 60, 0]] : []);
  mix = await create();
  const fd = fs.openSync(process.argv[2], "wx", 0o600);
  process.stdout.write("READY\n");
  for await (const line of readline.createInterface({ input: process.stdin })) {
    const { stereo, ...frame } = mix(JSON.parse(line));
    fs.writeSync(fd, stereo);
    process.stdout.write(JSON.stringify(frame) + "\n");
  }
  fs.closeSync(fd);
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
