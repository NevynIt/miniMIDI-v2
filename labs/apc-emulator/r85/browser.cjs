const assert = require("node:assert/strict");
const { chromium } = require("playwright");
const url = process.env.APC_LIVE_URL || "http://127.0.0.1:8103/";
(async () => {
  const b = await chromium.launch({ args: ["--mute-audio"] });
  try {
    const p = await b.newPage({ viewport: { width: 1400, height: 940 }, hasTouch: true });
    const errors = [];
    p.on("pageerror", (e) => errors.push(e.message));
    p.on("request", (r) => {
      if (!r.url().startsWith(url) && !r.url().startsWith("data:")) errors.push(r.url());
    });
    p.setDefaultTimeout(3500);
    const get = (sel) => p.locator(sel);
    const click = (sel) => get(sel).click();
    const text = (sel) => get(sel).innerText();
    const eq = async (sel, s) => assert.equal(await text(sel), s);
    const active = async (sel, on = true) =>
      assert.equal(await get(sel).evaluate((e) => e.classList.contains("on")), on);
    const pad = (n) => '.pad[data-note="' + n + '"]';
    const track = (n) => '.track[data-note="' + n + '"]';
    const lamp = (n) => p.evaluate((n) => document.querySelector("apc-key-25").led(n), n);
    await p.goto(url + "r85.html");
    await p.waitForSelector("#controls:enabled");
    assert.equal(await get(".brand").getAttribute("href"), "/minimidi");
    assert.equal(await get(".brand").getAttribute("aria-label"), "miniMIDI Labs");
    await eq("#page", "Drums");
    assert.equal((await lamp(32)).mode, "solid");
    await click("#hold");
    await active("#b4");
    await active("#sustain");
    await click("#chord");
    await eq("#page", "Choose a page");
    assert.equal(await text(pad(39) + " .hint"), "Files");
    await get(pad(39)).tap();
    await eq("#page", "Directory");
    await active("#b4");
    await active("#sustain");
    await click("#next");
    await eq("#name", "JAZZ 90▏");
    await click("#next");
    await eq("#page", "New name");
    assert.equal((await lamp(64)).mode, "solid");
    await click(track(64));
    await eq("#page", "Directory");
    assert.match(await text("#detail"), /1 writes?/);
    await click("#next");
    await click("#next");
    await eq("#page", "Name in use");
    assert.equal((await lamp(65)).mode, "solid");
    await click("#preview");
    await eq("#name", "Hidden");
    await click("#cancel");
    await eq("#page", "Save As");
    await click("#next");
    await click("#next");
    await eq("#page", "Directory");
    assert.match(await text("#detail"), /2 writes/);
    await click("#cancel");
    await eq("#page", "Drums");
    await active("#b4");
    await active("#sustain");
    await click("#hold");
    await active("#b4", false);
    await active("#sustain", false);
    await click('[data-route="0"]');
    await click("#hold");
    await p.waitForTimeout(100);
    await click("#chord");
    await eq("#page", "Drums");
    assert.match(await text("#guide"), /Lift Sustain/);
    await click("#hold");
    await click("#chord");
    await eq("#page", "Choose a page");
    await click("#cancel");
    await eq("#page", "Drums");
    await click('[data-route="2"]');
    await click("#early");
    for (let i = 0; i < 10; i++) {
      await get("#start").selectOption(String(i));
      await click("#hold");
      await click("#chord");
      await active("#b4");
      await active("#sustain");
      await eq("#page", i === 7 ? "Patterns" : "Directory");
      await click("#hold");
      await eq("#panel", "0 held");
    }
    await click("#preview");
    await click("#labels");
    await click("#hold");
    await p.evaluate(() => window.dispatchEvent(new Event("blur")));
    await active("#b4", false);
    await active("#sustain", false);
    await click("#reset");
    for (const width of [1440, 1024, 810, 600, 390, 320]) {
      await p.setViewportSize({ width, height: 945 });
      assert.ok(
        await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth + 1),
        "Overflow at " + width,
      );
      if ([1440, 390].includes(width))
        await p.screenshot({ path: "build/r85/site-" + width + ".png", fullPage: true });
    }
    if (!process.env.PREVIEW) {
      assert.equal(await get("#grid span").count(), 40);
      assert.match(await text("#metrics"), /112/);
      assert.deepEqual(errors, []);
      for (const method of ["keyboard", "pointer"]) {
        await p.route(new URL("/minimidi", url).href, (route) => route.fulfill({ body: "Labs" }));
        if (method === "keyboard") {
          await get(".brand").focus();
          await p.keyboard.press("Enter");
        } else await click(".brand svg");
        await p.waitForURL(new URL("/minimidi", url).href);
        if (method === "keyboard") await p.goBack();
      }
    }
    console.log(
      "Three shortcuts, ten pages, held notes, cancellation, create/replace, six widths passed",
      errors,
    );
  } finally {
    await b.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
