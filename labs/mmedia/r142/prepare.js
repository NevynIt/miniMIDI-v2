import { convert, frameSize, wavSize } from "./filter.js";
import { host, volume } from "./host.js";
export const limit = 64 * 1024 * 1024;
const spacing = {
  base: [0],
  one: [0, 12],
  octaves: [0, 12, 24],
  nearest: [0, 12, 24],
  dense: [0, 6, 12, 18, 24],
};
const number = (n) => Number(n.toFixed(8));
const bytes = (s) => new TextEncoder().encode(s);

function mapping(z) {
  const attributes = {
    path: z.path,
    rootNote: z.root,
    loNote: z.lo,
    hiNote: z.hi,
    loVel: z.low,
    hiVel: z.high,
    volume: number(z.gain / 4096),
    pan: number((100 * z.pan) / 127),
    tuning: z.cents / 100,
    ampEnvAttack: z.attack / 1000,
    ampEnvDecay: z.decay / 1000,
    ampEnvSustain: number(z.sustain / 32767),
    ampEnvRelease: z.release / 1000,
  };
  if (z.loop)
    Object.assign(attributes, {
      loopEnabled: true,
      loopStart: z.begin,
      loopEnd: z.end - 1,
      loopDuringRelease: z.loop === 1,
    });
  if (z.trigger & 1) attributes.trigger = "release";
  if (z.length !== 1 || z.trigger & 2)
    Object.assign(attributes, {
      seqMode: z.trigger & 2 ? "random" : "round_robin",
      seqLength: z.length,
      seqPosition: z.position,
    });
  // Generated paths and numbers only. No local names or XML are forwarded.
  return (
    "   <sample " +
    Object.entries(attributes)
      .map(([k, v]) => k + '="' + v + '"')
      .join(" ") +
    "/>\n"
  );
}

function target(src, step, format) {
  const mono = ["mono", "compact", "small", "slow"].includes(format);
  const reduce = ["16", "compact", "small", "slow"].includes(format);
  const rate = Math.min(
    src.rate,
    { rate: 22050, compact: 22050, small: 12000, slow: 11025 }[format] ??
      src.rate,
  );
  const channels = mono ? 1 : src.channels,
    bits = reduce ? 16 : src.bits;
  const stride = (2 ** (step / 12) * src.rate) / rate,
    down = Math.log2(src.rate / rate);
  const aligned =
    !src.loop || (!(step % 12) && !(src.begin % stride) && !(src.end % stride));
  const board = aligned && Number.isInteger(down) && down <= 2 && bits === 16;
  let frames = Math.round(src.frames / stride);
  if (board) {
    frames = Math.ceil(src.frames / 2 ** (Math.floor(step / 12) + down));
    if (step % 12) frames = Math.ceil((frames * 1073741824) / 1518500250);
  }
  if (!frames || stride > 28)
    throw Error("Sample too short or rate change too large");
  const dst = {
    ...src,
    rate,
    channels,
    bits,
    frames,
    root: src.root + step,
    begin: Math.round(src.begin / stride),
    end: Math.round(src.end / stride),
  };
  if (
    src.loop &&
    (dst.end <= dst.begin ||
      dst.end > frames ||
      Math.abs(
        1200 *
          Math.log2((src.end - src.begin) / (dst.end - dst.begin) / stride),
      ) > 5)
  )
    throw Error(
      "This loop would collapse or drift by over five cents. Choose fewer levels.",
    );
  return {
    src,
    dst,
    stride,
    step,
    down,
    board,
    size: board ? 512 + frames * frameSize(dst) : wavSize(dst),
  };
}

// Estimate first, before allocating audio. One file for each distinct PCM
// window, level and loop treatment. Keep R134's order within every key.
export function plan(source, { levels = "octaves", format = "keep" } = {}) {
  if (source.mask & ~4)
    throw Error("Mapping needs review. " + source.warnings.join(" · "));
  const jobs = new Map(),
    zones = [];
  const steps = spacing[levels];
  let total = 0;
  for (const z of source.zones) {
    const choices = steps.filter((s) => z.root + s <= 127);
    const split = (s) =>
      z.root + s - (levels === "nearest" ? 6 : choices[1] - 1);
    for (const [i, s] of choices.entries()) {
      const lo = i ? Math.max(z.lo, split(s)) : z.lo;
      const hi =
        i + 1 < choices.length
          ? Math.min(z.hi, split(choices[i + 1]) - 1)
          : z.hi;
      if (lo > hi) continue;
      const job = target(z, s, format);
      const key = JSON.stringify([
        z.path,
        z.offset,
        z.frames,
        z.rate,
        z.channels,
        z.bits,
        z.begin,
        z.end,
        s,
      ]);
      if (!jobs.has(key)) {
        job.path =
          "Waves/Level" + String(jobs.size + 1).padStart(2, "0") + ".wav";
        jobs.set(key, job);
        total += job.size;
      }
      zones.push({ ...job.dst, path: jobs.get(key).path, lo, hi });
    }
  }
  if (zones.length > 32 || jobs.size > 23)
    throw Error(
      "R134 compact limit exceeded. Choose fewer levels or a smaller preset.",
    );
  const path = "Prepared.dspreset";
  const xml = bytes(
    "<DecentSampler>\n <groups><group>\n" +
      zones.map(mapping).join("") +
      " </group></groups>\n</DecentSampler>\n",
  );
  return {
    zones,
    path,
    xml,
    total: total + xml.length,
    jobs: [...jobs.values()],
  };
}

export function prepare(input, plan, budget, progress = () => {}) {
  if (!Number.isFinite(budget) || plan.total > Math.min(limit, budget))
    throw Error("Copy exceeds the storage budget");
  const files = new Map([[plan.path, plan.xml]]);
  let clipped = 0;
  for (const [i, job] of plan.jobs.entries()) {
    const { out, clipped: n } = job.board
      ? input.convert(job)
      : convert(input.read, job.src, job.dst, job.stride);
    if (out.length !== job.size) throw Error("Unexpected output size");
    files.set(job.path, out);
    clipped += n;
    progress(i + 1, plan.jobs.length);
  }
  const reader = host(volume(files)),
    result = reader.scan(plan.path);
  if (result.zones.length !== plan.zones.length || result.mask & ~4)
    throw Error("R134 rejected an output mapping");
  for (const [i, z] of result.zones.entries()) {
    // Linked SF2 channels become simultaneously triggered panned mono zones.
    for (const k of Object.keys(z))
      if (k !== "offset" && k !== "link" && z[k] !== plan.zones[i][k])
        throw Error("R134 mapping changed · " + k);
  }
  return { reader, files, result, clipped };
}

export function demand(zones, key, velocity) {
  return Math.round(
    zones.reduce(
      (n, z) =>
        n +
        (key >= z.lo &&
        key <= z.hi &&
        velocity >= z.low &&
        velocity <= z.high &&
        !(z.trigger & 1) &&
        z.position === 1
          ? z.rate * frameSize(z) * 2 ** ((key - z.root + z.cents / 100) / 12)
          : 0),
      0,
    ),
  );
}
