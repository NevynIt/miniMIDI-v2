import { zipSync } from "fflate";
import { volume, host } from "./host.js";
import { plan, prepare, demand, limit } from "./prepare.js";
import { originals } from "./sources.js";
import sd from "./sd.json";
let original, input, copy, settings;

function estimate(config) {
  const before = plan(original, { levels: "base" }).total;
  const base = plan(original, { ...config, levels: "base" }).total;
  const p = plan(original, config);
  const fit = [];
  for (const [levels, label] of [
    ["base", "base only"],
    ["one", "+12"],
    ["octaves", "+12 and +24"],
    ["dense", "six-semitone steps"],
  ]) {
    try {
      const t = plan(original, { ...config, levels }).total;
      if (t <= Math.min(config.budget, limit)) fit.push(label);
    } catch {
      /* That spacing may exceed the compact reader's limits. */
    }
  }
  return {
    before,
    base,
    total: p.total,
    fit,
    zones: p.zones,
    files: p.jobs.length,
    board: p.jobs.filter((x) => x.board).length,
    limit,
  };
}
function render(o) {
  const trace =
    o.speed === "sd"
      ? sd
      : [o.speed === "stall" ? 34000 : Number(o.speed) * 1000];
  const options = { ...o, trace, stall: o.speed === "stall" ? 8 : 0 };
  const trial = (reader, selection) => {
    const run = reader.play(selection, options);
    const first = o.mode >= 6 || [60, 72, 84].includes(o.key) ? 60 : o.key;
    const rates = [0, 12, 24].map((offset) =>
      demand(selection.zones, first + offset, o.mode >= 6 ? 32 : o.velocity),
    );
    return { ...run, ms: 4000, rates, firstKey: first };
  };
  return [
    trial(input, original),
    copy ? trial(copy.reader, copy.result) : null,
  ];
}
onmessage = ({ data }) => {
  try {
    if (data.action === "zip") {
      if (!copy) throw Error("Prepare a copy first");
      const archive = zipSync(
        { Prepared: Object.fromEntries(copy.files) },
        { level: 0 },
      );
      postMessage({ archive }, [archive.buffer]);
      return;
    }
    if (data.action === "open") {
      original = input = copy = null;
      input = host(volume(data.files ?? originals()));
      const meta = input.describe(data.path, data.ordinal);
      postMessage({ meta });
      original = input.scan(data.path, data.ordinal);
    }
    if (data.action === "open" || data.action === "plan") {
      copy = null;
      settings = data.settings;
      if (!original) throw Error("Choose a supported preset");
      const stats = estimate(settings);
      postMessage({
        stats,
        title: original.title,
        warnings: original.warnings,
      });
    }
    if (data.action === "prepare") {
      copy = null;
      copy = prepare(
        input,
        plan(original, settings),
        settings.budget,
        (step, count) => postMessage({ step, count }),
      );
    }
    const runs = render(data.phrase);
    postMessage(
      { runs, clipped: copy?.clipped },
      runs
        .filter(Boolean)
        .flatMap((r) => [r.marks.buffer, ...r.pcm.map((x) => x.buffer)]),
    );
  } catch (error) {
    postMessage({ error: error.message });
  }
};
