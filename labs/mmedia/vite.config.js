import { defineConfig } from "vite";

export default defineConfig(({ mode }) => ({
  base: "./",
  server: { host: "127.0.0.1" },
  // The offline gallery takes the four static files directly from public/.
  build:
    mode === "snapshot" ? { outDir: "artifacts", copyPublicDir: false } : {},
}));
