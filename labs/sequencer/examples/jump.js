// R03. One input score for the headless player, test receiver and offline listening page.
// Only the C++ player reads musical time. The receiver sees delivered MIDI in order.
const Jump = (() => {
  const step = 720000, frames = 6000, bar = 16 * frames, target = 8 * 16;
  const score = ['load 0 3', 'tempo 120000'];
  for (const tr of [5, 6]) score.push(`length ${tr} 0 ${12 * 16 * step} 1`);
  const put = (at, status, a, b = 0, gate = 0, tr = 6) =>
    score.push(['put', tr, 0, at * step, gate * step, status + tr, a, b, 0].join(' '));

  // A literal held D. A separate generated E has already committed its gate and echo at the cut.
  put(0, 192, 0);
  put(0, 176, 11, 112);
  put(0, 144, 50, 95);
  score.push(`mix 5 0 100 0 0 0 0 0 1 ${3 * step}`);
  put(14, 144, 76, 80, 3, 5);
  put(32, 128, 50);
  put(48, 192, 1);
  for (let n = 0; n < 8; n++) put(64 + 4 * n, 176, 11, 103 - 9 * n);
  put(96, 176, 20, 127); // CC20 is a cable switch only in this test receiver.

  const motifs = [[62, 65, 69, 72], [64, 69, 72, 76], [60, 64, 67, 71], [57, 62, 65, 69]];
  for (let i = 0; i < 8; i++) {
    const notes = motifs[i % 4];
    [0, 3, 6, 10, 12].forEach((dt, j) =>
      put(i * 16 + dt, 144, notes[[0, 2, 1, 3, 2][j]], j ? 80 : 99, j === 3 ? 1 : 2));
  }
  // An existing one-shot request and a repeatable pattern note share bar 9.
  score.push(`request 9 6 0 3 0 182 1 9 0 900 ${target * step}`);
  [69, 65, 62, 64, 72, 69].forEach((note, i) => put(target + 3 * i, 144, note, 100, 2));
  put(target + 18, 144, 62, 98, 3);

  class Receiver {
    constructor() {
      this.program = 0;
      this.expression = 127;
      this.route = 0;
      this.held = 0;
    }
    accept(row) {
      const [, , tr, port, status, a, b] = row;
      if (port === 5) return 'cue';
      if (tr === 6 && status === 198) {
        this.program = a;
        return 'program';
      }
      if (tr === 6 && status === 182 && a === 11) {
        this.expression = b;
        return 'fade';
      }
      if (tr === 6 && status === 182 && a === 20) {
        this.route = Number(b >= 64);
        return 'route';
      }
      if ((status & 240) === 176) return 'cc';
      const on = (status & 240) === 144 && b;
      if (tr === 6 && a === 50) this.held = Math.max(0, this.held + (on ? 1 : -1));
      return on ? 'on' : 'off';
    }
  }
  const call = (engine, cmd) =>
    JSON.parse(engine.ccall('run', 'string', ['string', 'number'], [cmd, 0]));
  const jump = `seek ${target}`;
  const cut = `advance ${bar}`;
  const finish = [`advance ${2 * bar}`, 'panic'];
  const paths = {
    straight: [`advance ${8 * bar}`, ...finish],
    exact: [cut, jump, ...finish],
    between: [cut, `seek ${target + 1}`, ...finish],
    backward: [`advance ${8 * bar + 4 * frames}`, 'seek 16', `advance ${2 * frames}`, jump, ...finish],
    repeated: [cut, jump, `advance ${3 * frames}`, jump, `advance ${3 * frames}`, jump, ...finish],
  };
  return { score, paths, bar, frames, target, step, Receiver, call };
})();
if (typeof module !== 'undefined') module.exports = Jump;
