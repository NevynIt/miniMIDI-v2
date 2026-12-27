const fs = require("node:fs"),
  { fflate, renderScene, read, wave, scenes } = require("./runtime.cjs");
for (const zip of ["Tracks", "Rhythm"]) {
  const raw = new Uint8Array(
    fs.readFileSync("/tmp/minimidi-circuit/" + zip + ".zip"),
  );

  const files = fflate.unzipSync(raw);
  for (const path of Object.keys(files)
    .sort()
    .filter((n) => !n.includes("__MACOSX") && n.endsWith(".ncs"))) {
    const bytes = files[path],
      song = read(bytes),
      bank = new Map(),
      dir = path.split("/Sessions/")[0];
    for (const [n, b] of Object.entries(files))
      if (n.startsWith(dir + "/PCM/") && n.endsWith(".wav"))
        bank.set(parseInt(n.split("/").pop()), wave(b));
    const rows = scenes(song, bytes),
      summary = {
        path,
        bpm: song.bpm,
        scenes: rows.length,
        frames: 0,
        peak: 0,
        ms: 0,
        silent: [],
        renders: [],
      };
    const start = Date.now();
    for (const scene of rows) {
      const r = renderScene({ song, bytes, bank }, scene);
      summary.renders.push({
        scene: scene.name,
        frames: r.pcm.length,
        peak: r.peak,
        cuts: r.stats.cuts,
        sha256: require("node:crypto")
          .createHash("sha256")
          .update(r.pcm)
          .digest("hex"),
      });
      if (!r.peak) summary.silent.push(scene.name);
      summary.frames += r.pcm.length;
      summary.peak = Math.max(summary.peak, r.peak);
      for (const [k, v] of Object.entries(r.stats))
        summary[k] = (summary[k] || 0) + v;
    }
    summary.ms = Date.now() - start;
    console.log(JSON.stringify(summary));
  }
}
