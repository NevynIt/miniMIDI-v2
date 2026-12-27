const { chromium } = require("playwright"),
  assert = require("node:assert/strict"),
  fs = require("fs");
(async () => {
  const b = await chromium.launch({
    executablePath:
      process.env.CHROMIUM ||
      "/opt/playwright/chromium-1161/chrome-linux/chrome",
    args: ["--mute-audio", "--no-sandbox"],
  });
  try {
    for (const url of [
      "http://127.0.0.1:8111/",
      require("node:url").pathToFileURL(__dirname + "/trace.html").href,
    ]) {
      const p = await b.newPage({ viewport: { width: 375, height: 812 } });
      const errors = [];
      p.on("pageerror", (e) => errors.push(e.message));
      await p.goto(url);
      p.setDefaultTimeout(4000);
      if (url.startsWith("http")) await p.click('a[href="comm/"]');
      assert.equal(await p.getAttribute("header a", "href"), "/minimidi");
      await p.click("#replay");
      assert.match(await p.innerText("#log"), /BUSY/);
      assert.match(await p.innerText("#log"), /frame 128/);
      assert.match(
        await p.innerText("#log"),
        /C0 90 note 62 v81 → C1 90 note 62 v70 → C0 80/,
      );
      assert.equal(await p.locator(".slots .on").count(), 4);
      const click = (a) => p.click('[data-a="' + a + '"]');
      for (const a of [5, 7, 6, 7, 8, 9, 10, 1]) await click(a);
      assert.match(await p.innerText("#state"), /DOWN/);
      assert.match(await p.innerText("#log"), /4f 4b 0a/);
      await click(0);
      assert.equal(await p.locator(".slots .on").count(), 0);
      assert(
        await p.evaluate(
          () => document.documentElement.scrollWidth <= innerWidth,
        ),
      );
      assert.deepEqual(errors, []);
      console.log(
        "PASS",
        url,
        "pressure, order, CDC, detach, reconnect, 375px",
      );
      await p.close();
    }
  } finally {
    await b.close();
  }
})();
