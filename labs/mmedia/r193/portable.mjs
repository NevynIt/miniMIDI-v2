import { host, volume } from "../r142/host.js";
import { plan, prepare } from "../r142/prepare.js";
import { wav, check } from "./sampler.mjs";
// Work from immutable selections. Keep the original kit and every prepared asset.
export function portable(files, path, ordinal = 0, key = 60, velocity = 99) {
  const reader = host(volume(files)),
    selection = reader.scan(path, ordinal);
  check(!selection.mask, "unsupported mapping");
  const kit = prepare(reader, plan(selection), 64 * 1024 * 1024);
  const hit = kit.reader.play(kit.result, { key, velocity, trace: [0] });
  check(hit.peak && !hit.missing && !hit.starved, "silent or starved");
  const mono = Int16Array.from(hit.pcm[0], (x, i) =>
    Math.round((x + hit.pcm[1][i]) / 2),
  );
  return {
    original: files,
    prepared: kit.files,
    recording: wav(mono),
    loss: {
      path,
      ordinal,
      key,
      velocity,
      clipped: hit.clipped,
      frames: mono.length,
      warning:
        "Four second mono audition, stereo collapsed, layers, velocity, release and loops fixed. Preserve source kit.",
    },
  };
}
