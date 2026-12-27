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
      await p.click('a[href="q04/"]');
      assert.equal(await p.locator("nav a").first().getAttribute("href"),"/minimidi");
      assert.equal(await p.locator("#run option").count(),38);
      assert.match(await p.innerText("#bars"),/34.096/);
      await p.click("#compare");
      assert.match(await p.innerText("#bars"),/6.018/);
      await p.selectOption("#take","2");
      await p.focus("#eventN"); await p.keyboard.press("End");
      assert.match(await p.innerText("#detail"),/#192 /);
      await p.selectOption("#access","3");
      assert.match(await p.innerText("#tail"),/0 stalls/);
      assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await p.selectOption("#cut","2");
      assert.match(await p.innerText("#gap"),/794010.*session 3 → 4/);
      assert.deepEqual(errors,[]);
      console.log("PASS trace, navigation, burst, event, storage",width);
      await p.close();
    }
  } finally {await browser.close()}
})().catch(e=>{console.error(e);process.exit(1)});
