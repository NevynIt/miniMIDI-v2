import { readFileSync } from "node:fs";
import { build, defineConfig } from "vite";

// Bundle the same preview engine for an offline HTML download without
// changing the measured SD and flash files or adding a gallery dependency.
function offlineEditor() {
  const name = "virtual:reed-editor";
  return {
    name: "mmedia-offline-editor",
    resolveId(id) {
      if (id === name) return "\0" + name;
    },
    async load(id) {
      if (id !== "\0" + name) return;
      const result = await build({
        configFile: false,
        publicDir: false,
        logLevel: "error",
        build: {
          write: false,
          lib: {
            entry: "src/web-editor.js",
            name: "ReedEditor",
            formats: ["iife"],
          },
        },
      });
      const chunk = result[0].output.find((file) => file.type === "chunk");
      for (const module of Object.keys(chunk.modules))
        if (!module.startsWith("\0")) this.addWatchFile(module);
      return "export default " + JSON.stringify(chunk.code);
    },
  };
}

export default defineConfig(({ mode }) => ({
  base: "./",
  plugins: [
    offlineEditor(),
    {
      name: "slice-recorder",
      generateBundle() {
        this.emitFile({
          type: "asset",
          fileName: "assets/library272.html",
          source: readFileSync("r272/index.html", "utf8").replace(
            '<script src="data.js"></script>',
            () =>
              "<script>" + readFileSync("r272/data.js", "utf8") + "</script>",
          ),
        });
        this.emitFile({
          type: "asset",
          fileName: "assets/catalog263.html",
          source: readFileSync("r263/index.html", "utf8").replace(
            '<script src="data.js"></script>',
            () =>
              "<script>" + readFileSync("r263/data.js", "utf8") + "</script>",
          ),
        });
        this.emitFile({
          type: "asset",
          fileName: "assets/media241.html",
          source: readFileSync("r241/index.html", "utf8").replace(
            '<script src="probe.js"></script>',
            () =>
              "<script>" + readFileSync("r241/probe.js", "utf8") + "</script>",
          ),
        });
        const js = readFileSync("r193/sampler.mjs", "utf8");
        const source = readFileSync("r193/index.html", "utf8")
          .replace(
            'import { frames, render, wav } from "./sampler.mjs";',
            () => js,
          )
          .replace(
            'import { samples, PackError } from "../r202/zip.mjs";',
            () => readFileSync("r202/zip.mjs", "utf8"),
          );
        this.emitFile({
          type: "asset",
          fileName: "assets/recorder.html",
          source,
        });
      },
    },
  ],
  server: { host: "127.0.0.1" },
  // The offline gallery takes the four static files directly from public/.
  build:
    mode === "snapshot" ? { outDir: "artifacts", copyPublicDir: false } : {},
}));
