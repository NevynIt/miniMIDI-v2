const { chromium } = require("playwright"),
  assert = require("node:assert/strict");
(async () => {
  const browser = await chromium.launch({
    executablePath:
      process.env.CHROMIUM ||
      "/opt/playwright/chromium-1161/chrome-linux/chrome",
    args: ["--mute-audio", "--no-sandbox"],
  });
  try {
    for (const url of [
      "http://127.0.0.1:8111/circuit/",
      require("node:url").pathToFileURL(
        process.argv[2] || "r198/site/index.html",
      ).href,
    ]) {
      const page = await browser.newPage({
        viewport: { width: 390, height: 844 },
      });
      const errors = [];
      page.on("pageerror", (e) => errors.push(e.message));
      await page.addInitScript(() => {
        window.AudioContext = class extends AudioContext {
          constructor() {
            super({ sinkId: { type: "none" } });
          }
        };
      });
      await page.goto(url);
      page.setDefaultTimeout(10000);
      const button = page.getByLabel("Open Tracks or Rhythm");
      assert(await button.isVisible());
      assert(
        await page
          .getByText("Open either Pack ZIP", { exact: false })
          .isVisible(),
      );
      const select = async (files) => {
        const [chooser] = await Promise.all([
          page.waitForEvent("filechooser"),
          button.click(),
        ]);
        assert(chooser.isMultiple());
        await chooser.setFiles(files);
      };
      const z = ["Tracks", "Rhythm"].map(
        (n) => "/tmp/minimidi-circuit/" + n + ".zip",
      );
      for (const [files, count] of [
        [[z[0]], 31],
        [[z[1]], 16],
        [z, 47],
      ]) {
        await select(files);
        const loading = page
          .locator("#importState")
          .filter({ hasText: "Loading" });
        await loading.waitFor();
        console.log(url, await loading.innerText());
        await page
          .getByText(count + " projects ready", { exact: false })
          .waitFor();
        assert.equal(await page.locator("#project option").count(), count);
        assert.equal(await page.innerText("#sound"), "Enable sound");
        await page.click("#play");
        await page
          .locator("#counter")
          .filter({ hasText: "tail cuts" })
          .waitFor();
        console.log(count, await page.innerText("#counter"));
        await page.click("#stop");
      }
      await select({
        name: "invalid.zip",
        mimeType: "application/zip",
        buffer: Buffer.from("bad"),
      });
      await page
        .locator("#status")
        .filter({ hasText: "Open failed" })
        .waitFor();
      assert.equal(await page.locator("#project option").count(), 47);
      console.log(await page.innerText("#status"));
      assert.deepEqual(errors, []);
      await page.close();
    }
  } finally {
    await browser.close();
  }
})();
