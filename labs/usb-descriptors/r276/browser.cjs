const { chromium } = require("playwright"),
  assert = require("node:assert/strict"),
  fs = require("node:fs");
(async () => {
  const browser = await chromium.launch({
    executablePath:
      process.env.CHROMIUM ||
      "/opt/playwright/chromium-1161/chrome-linux/chrome",
    args: ["--mute-audio", "--no-sandbox"],
  });
  try {
    for (const width of [360, 1280]) {
      const p = await browser.newPage({ viewport: { width, height: 820 } });
      const errors = [];
      p.on("pageerror", (e) => errors.push(e.message));
      const root = process.argv[2] || "http://127.0.0.1:8111/";
      await p.goto(root);
      p.setDefaultTimeout(4000);
      await p.click('a[href="q03/"]');
      assert.equal(await p.getAttribute("header a", "href"), "/minimidi");
      assert.equal(await p.locator("#chart i").count(), 100);
      assert.match(await p.innerText("#stamp"), /22.21%/);
      const bytes = fs.readFileSync(__dirname + "/results/rows.bin");
      for (const [k, pos] of [
        ["span", 18],
        ["gap", 6],
        ["late", 9],
        ["irqMax", 2],
        ["taskMax", 5],
      ]) {
        await p.selectOption("#metric", k);
        const v = Array.from({ length: 100 }, (_, i) =>
          bytes.readUInt32LE((19 * i + pos) * 4),
        );
        assert(
          (await p.innerText("#stamp")).includes(
            (Math.max(...v) / 144).toFixed(2),
          ),
        );
        assert.deepEqual(await p.evaluate(() => rows.map(amount)), v);
      }
      await p.click("#detach");
      assert.match(await p.innerText("#stamp"), /disconnected/);
      await p.click("#next");
      assert.match(await p.innerText("#stamp"), /mounted/);
      await p.locator("#bin").press("Home");
      assert.equal(await p.inputValue("#bin"), "0");
      await p.click("#peak");
      assert(
        await p.evaluate(
          () => document.documentElement.scrollWidth <= innerWidth,
        ),
      );
      assert.deepEqual(errors, []);
      console.log(
        "PASS",
        width,
        "all 500 timing points, CPU peak, detach, second mount, keyboard",
      );
      await p.close();
    }
  } finally {
    await browser.close();
  }
})();
