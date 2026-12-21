export default {
  workers: 1,
  webServer: {
    command: "npm run preview -- --port 4179 --strictPort",
    url: "http://127.0.0.1:4179",
  },
  use: {
    baseURL: "http://127.0.0.1:4179",
    launchOptions: { args: ["--mute-audio"] },
    channel: process.env.BROWSER_CHANNEL || undefined,
  },
};
