const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const fs = require("node:fs");
(async () => {
  const browser = await chromium.launch({
    executablePath:
      process.env.CHROMIUM ||
      "/opt/playwright/chromium-1161/chrome-linux/chrome",
    args: ["--mute-audio", "--no-sandbox"],
  });
  const root = process.argv[2] || "http://127.0.0.1:8111/";
  try {
    const a = await (await browser.newContext()).newPage();
    await a.route(root + "minimidi", (r) =>
      r.fulfill({ body: "Labs route stub" }),
    );
    await a.goto(root);
    await a.click('a[href="circuit/"]');
    assert.equal(a.url(), root + "circuit/");
    const b = await a.context().newPage();
    await b.goto(a.url());
    await a.click("#sound");
    await b.getByText("Mute sound", { exact: true }).waitFor();
    await b.click("#sound");
    await a.getByText("Enable sound", { exact: true }).waitFor();
    await b.close();
    for (const f of ["index.html", "controller.html", "exchange.html"]) {
      const response = await a.goto(root + "circuit/" + f);
      assert((await response.body()).equals(fs.readFileSync("r198/site/" + f)));
      const home = a.locator('header a[href="/minimidi"]');
      await home.focus();
      await a.keyboard.press("Enter");
      await a.waitForURL(root + "minimidi");
      console.log(f, "host bytes and keyboard route OK");
      await a.goto("file://" + process.cwd() + "/r198/site/" + f);
      assert.equal(
        await a.locator("#sound,[data-sound]").first().innerText(),
        "Enable sound",
      );
    }
    await a.goto(root + "circuit/");
    await a.addInitScript(() =>
      Object.defineProperty(window, "localStorage", {
        get() {
          throw Error("Blocked");
        },
      }),
    );
    await a.reload();
    await a.click("#sound");
    assert.equal(await a.innerText("#sound"), "Mute sound");
    await a.click("#sound");
    assert.equal(await a.innerText("#sound"), "Enable sound");
    console.log(
      "PASS lab entry, two-tab sync, static files and blocked preference",
    );
  } finally {
    await browser.close();
  }
})();
