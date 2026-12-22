import { test, expect } from "@playwright/test";
import { pathToFileURL } from "node:url";

// Chromium itself is muted. Probe the actual last node before the destination
// and watch HTML media separately, including voices which never enter the DOM.
async function monitor(page) {
  const errors = [];
  page.on("pageerror", (e) => errors.push(e.message));
  await page.addInitScript(() => {
    window.voices = [];
    window.starts = [];
    window.outputs = [];
    const connect = AudioNode.prototype.connect;
    AudioNode.prototype.connect = function (node, ...args) {
      if (node === this.context.destination) {
        const meter = this.context.createAnalyser();
        meter.fftSize = 1024;
        connect.call(this, meter);
        window.outputs.push({ node: this, meter });
      }
      return connect.call(this, node, ...args);
    };
    window.peak = () =>
      Math.max(
        0,
        ...window.outputs.map(({ meter }) => {
          const data = new Float32Array(meter.fftSize);
          meter.getFloatTimeDomainData(data);
          return Math.max(...data.map(Math.abs));
        }),
      );
    const play = HTMLMediaElement.prototype.play;
    HTMLMediaElement.prototype.play = function () {
      window.voices.push(this);
      return play.call(this);
    };
    const start = AudioBufferSourceNode.prototype.start;
    AudioBufferSourceNode.prototype.start = function (...args) {
      if (this.buffer?.length > 512) window.starts.push(this.buffer);
      return start.apply(this, args);
    };
  });
  return errors;
}
async function toggle(page, on, key = "Enter") {
  const button = page.getByRole("button", {
    name: on ? "Enable sound" : "Mute sound",
    exact: true,
  });
  await expect(button).toHaveCount(1);
  await button.press(key);
  await expect(button).toHaveCount(0);
  await expect(page.locator("#sound")).toHaveAttribute(
    "aria-pressed",
    String(on),
  );
}
async function silent(page) {
  await expect.poll(() => page.evaluate(() => window.peak())).toBe(0);
  expect(
    await page.evaluate(() => window.voices.every((a) => a.paused || a.muted)),
  ).toBe(true);
}
async function mute(page) {
  // Read synchronously on the actual click, before a render quantum elapses.
  await page.evaluate(() => {
    document.querySelector("#sound").addEventListener(
      "click",
      () => {
        window.closedGate =
          window.outputs.every(({ node }) => node.gain.value === 0) &&
          window.voices.every((a) => a.paused || a.muted);
      },
      { once: true },
    );
  });
  await toggle(page, false, "Space");
  expect(await page.evaluate(() => window.closedGate)).toBe(true);
  await silent(page);
}
async function signal(page) {
  await expect
    .poll(() => page.evaluate(() => window.peak()), { intervals: [10, 12, 14] })
    .toBeGreaterThan(0.0001);
}
async function lastChannels(page) {
  return page.evaluate(() => {
    const b = window.starts.at(-1);
    return Array.from({ length: b.numberOfChannels }, (_, ch) => {
      const samples = Int16Array.from(b.getChannelData(ch), (x) => x * 65536);
      let crc = -1;
      for (const x of new Uint8Array(samples.buffer)) {
        crc ^= x;
        for (let i = 0; i < 8; i++)
          crc = (crc >>> 1) ^ (crc & 1 ? 0xedb88320 : 0);
      }
      return [
        b.length,
        b.sampleRate,
        (~crc >>> 0).toString(16).padStart(8, "0"),
      ];
    });
  });
}
test("Reed plays the exact rich, APC and fallback renders, cancelling edits and mute", async ({
  page,
}) => {
  const errors = await monitor(page);
  await page.goto("/#r90");
  await page.click("#reedPlay");
  await expect(page.locator("#reedPlayback")).toContainText("Enable sound");
  await toggle(page, true);
  expect(
    await page.evaluate(() => [window.starts.length, window.outputs.length]),
  ).toEqual([0, 0]);
  async function check(crc) {
    await expect(page.locator("#reedChecksum")).toContainText(crc);
    await page.click("#reedPlay");
    await expect(page.locator("#reedCursor")).toBeVisible();
    await signal(page);
    const channel = [184320, 48000, crc];
    expect(await lastChannels(page)).toEqual([channel, channel]);
  }
  await check("38df0953");
  const frame = page.frameLocator("#reedFrame");
  await frame.getByRole("slider", { name: "Drive" }).press("ArrowRight");
  await expect(page.locator("#reedCursor")).toBeHidden();
  await silent(page);
  await check("42465b4e");
  await page.getByLabel("Increase Tone").click();
  await check("31efdbd0");
  await page.click("#reedSave");
  await page.click("#reedToggle");
  await frame.locator("#level").press("ArrowRight");
  await check("ec93d379");
  await mute(page);
  await expect(page.locator("#reedCursor")).toBeHidden();
  await toggle(page, true);
  await silent(page);
  expect(await page.evaluate(() => window.starts.length)).toBe(4);
  await check("ec93d379");
  await page.click("#reedBack");
  await silent(page);
  await page.reload();
  await expect(page.locator("#sound")).toHaveText("Mute sound");
  await silent(page);
  expect(errors).toEqual([]);
});

test("NIGHT 8 stops in flight and during playback, with no scheduled replay on re-enable", async ({
  page,
}) => {
  const errors = await monitor(page);
  await page.goto("/#r46");
  await toggle(page, true);
  await page.evaluate(() => {
    document.querySelector("#nightPlay").click();
    document.querySelector("#sound").click();
    document.querySelector("#sound").click();
  });
  await page.click("#nightPlay");
  await signal(page);
  expect(await page.evaluate(() => window.starts.length)).toBe(1);
  await mute(page);
  await expect(page.locator("#nightCursor")).toBeHidden();
  await toggle(page, true);
  await silent(page);
  expect(await page.evaluate(() => window.starts.length)).toBe(1);
  expect(errors).toEqual([]);
});

test("all three A/B songs and both generated banks pass through the sound switch", async ({
  page,
}) => {
  const errors = await monitor(page);
  await page.goto("/#compare");
  await expect(page.locator("#bankA option")).toHaveCount(2);
  await page.click("#abPlay");
  await expect(page.locator("#abStatus")).toContainText("Muted");
  await silent(page);
  for (const i of [0, 1, 2]) {
    await toggle(page, true);
    await page.selectOption("#song", { index: i });
    await silent(page);
    await page.click("#abPlay");
    await signal(page);
    await page
      .locator(".abSide")
      .nth(i % 2)
      .click();
    await signal(page);
    await mute(page);
    await expect(page.locator("#abPlay")).toContainText("Play");
  }
  expect(errors).toEqual([]);
});

test("demo phrases, original samples, SoundFonts and prepared voices share one mute", async ({
  page,
}) => {
  const errors = await monitor(page);
  await page.goto("/");
  // A preference from before opt-in must not initiate playback.
  await page.evaluate(() => localStorage.setItem("miniMIDI.autoplay", "on"));
  await page.click("#demo");
  await page.click("#riff");
  await page.click("#samplePlay");
  expect(await page.evaluate(() => window.voices.length)).toBe(0);
  await toggle(page, true, "Space");
  await expect(page.locator("#keys .lit")).toHaveCount(0);
  await page.click("#riff");
  await expect
    .poll(() =>
      page.evaluate(() => window.voices.some((a) => !a.muted && !a.paused)),
    )
    .toBe(true);
  await mute(page);
  await toggle(page, true);
  await page.locator("#sample").selectOption({ index: 1 });
  await silent(page);
  await page.click("#samplePlay");
  await expect
    .poll(() => page.locator("audio").evaluate((a) => a.currentTime))
    .toBeGreaterThan(0);
  await mute(page);
  await expect(page.locator("#keys .lit")).toHaveCount(0);
  expect(await page.evaluate(() => window.voices.length)).toBe(2);
  for (const name of ["Cloud Keys", "Copper Pluck"]) {
    await page.getByRole("button", { name: "Open " + name }).click();
    await expect(page.locator("#patchLabel")).toContainText(name);
    await toggle(page, true);
    await silent(page);
    await page.keyboard.down("s");
    await signal(page);
    await mute(page);
    await page.keyboard.up("s");
    await expect(page.locator("#keys .lit")).toHaveCount(0);
  }
  await page.click("#closePlay");
  await page.locator(".samplePrepare").first().click();
  await page.click("#sMake");
  await page.click("#sPlay");
  await silent(page);
  await toggle(page, true);
  await page.click("#sWet");
  await page.click("#sPlay");
  await signal(page);
  await mute(page);
  await expect(page.locator("#sPlay")).toContainText("Phrase");
  await toggle(page, true);
  await silent(page);
  await page.click("#sClose");
  await expect(page.locator("main > header #sound")).toHaveText("Mute sound");
  expect(await page.evaluate(() => window.outputs.length)).toBe(1);
  expect(errors).toEqual([]);
});

test("the header stays accessible on narrow routes and in both modal players", async ({
  page,
}) => {
  const errors = await monitor(page);
  await page.route("**/minimidi", (route) =>
    route.fulfill({ contentType: "text/html", body: "Labs menu" }),
  );
  await page.setViewportSize({ width: 320, height: 780 });
  for (const section of [
    "#library",
    "#r46",
    "#compare",
    "#r90",
    "#r98",
    "#r115",
    "#r134",
    "#r142",
    "#r139",
    "player",
    "sampler",
  ]) {
    await page.goto(section.startsWith("#") ? "/" + section : "/");
    if (section === "player" || section === "sampler") {
      await page.click("#demo");
      await page.waitForSelector("#keys button");
      if (section === "sampler") {
        await page.click("#closePlay");
        await page.locator(".samplePrepare").first().click();
        await page.click("#sMake");
        await page.locator("#sPlay").waitFor();
      }
    }
    const brand = page.getByRole("link", { name: "miniMIDI Labs" });
    await expect(brand).toHaveCount(1);
    await expect(brand).toHaveAttribute("href", "/minimidi");
    await expect(brand).toHaveText("miniMIDI");
    await expect(brand.locator("svg")).toBeInViewport();
    await expect(page.locator("header #sound")).toBeInViewport();
    await expect(page.locator("header #sound")).toHaveText("Enable sound");
    expect(
      await page.evaluate(() => document.documentElement.scrollWidth),
    ).toBe(320);
    if (section === "sampler" || section === "#compare")
      await brand.locator("svg").click();
    else await brand.press("Enter");
    await expect(page).toHaveURL(/\/minimidi$/);
  }
  expect(errors).toEqual([]);
});

test("playable HTML preserves both editor states offline, including sound opt-in and home", async ({
  page,
}, info) => {
  const errors = await monitor(page);
  await page.setViewportSize({ width: 320, height: 780 });
  await page.goto("/#r90");
  await toggle(page, true);
  await page.waitForSelector("#reedChecksum:text('38df0953')");
  await page.getByLabel("Increase Drive").click();
  await page.click("#reedSave");
  await expect(page.locator("#reedRevision")).toHaveText("Rev 2 · Saved");
  const copies = [];
  for (const name of ["rich", "tiny"]) {
    if (name === "tiny") {
      await page.click("#reedToggle");
      await page.frameLocator("#reedFrame").locator("#tone").waitFor();
    }
    const wait = page.waitForEvent("download");
    await page.click("#reedWeb");
    const path = info.outputPath(name + ".html");
    await (await wait).saveAs(path);
    copies.push(pathToFileURL(path).href);
  }
  await page.route("**/minimidi", (route) =>
    route.fulfill({ contentType: "text/html", body: "Labs menu" }),
  );
  for (const url of copies) {
    await page.context().setOffline(true);
    await page.goto(url);
    const home = page.locator("header a.brand");
    await expect(home).toHaveAttribute(
      "href",
      "http://127.0.0.1:4179/minimidi",
    );
    await expect(home.locator("svg")).toBeInViewport();
    expect((await home.locator("svg").boundingBox()).height).toBeLessThan(30);
    expect(
      await page.evaluate(() => document.documentElement.scrollWidth),
    ).toBe(320);
    await page.click("#listen");
    await expect(page.locator("#playStatus")).toContainText("Enable sound");
    await toggle(page, true);
    expect(await page.evaluate(() => window.outputs.length)).toBe(0);
    await page.click("#listen");
    await signal(page);
    expect((await lastChannels(page))[0]).toEqual([184320, 48000, "42465b4e"]);
    await page.locator("input[type=range]").nth(1).press("ArrowRight");
    await silent(page);
    await page.click("#listen");
    await signal(page);
    expect((await lastChannels(page))[0]).toEqual([184320, 48000, "31efdbd0"]);
    await mute(page);
    await page.context().setOffline(false);
    await home.press("Enter");
    await expect(page).toHaveURL(/\/minimidi$/);
  }
  expect(errors).toEqual([]);
});

test("same-origin tabs remember sound and stop one another without autoplay", async ({
  page,
  context,
}) => {
  const errors = await monitor(page);
  const peer = await context.newPage();
  const peerErrors = await monitor(peer);
  await page.goto("/#r46");
  const key = "minimidi.sound";
  const preference = (p) => p.evaluate((k) => localStorage.getItem(k), key);
  expect(await preference(page)).toBeNull();
  await toggle(page, true);
  expect(await preference(page)).toBe("on");
  await peer.goto("/#r90");
  await expect(peer.locator("#sound")).toHaveText("Mute sound");
  expect(
    await peer.evaluate(() => [window.outputs.length, window.starts.length]),
  ).toEqual([0, 0]);
  await peer.click("#reedPlay");
  await signal(peer);
  await mute(page);
  await expect(peer.locator("#sound")).toHaveText("Enable sound");
  await expect(peer.locator("#reedCursor")).toBeHidden();
  await silent(peer);
  expect(await preference(peer)).toBe("off");
  await peer.reload();
  await expect(peer.locator("#sound")).toHaveAttribute("aria-pressed", "false");
  await toggle(peer, true);
  await expect(page.locator("#sound")).toHaveText("Mute sound");
  expect(await page.evaluate(() => window.starts.length)).toBe(0);
  await page.click("#nightPlay");
  await signal(page);
  await mute(peer);
  await expect(page.locator("#nightCursor")).toBeHidden();
  await silent(page);
  await peer.evaluate((k) => localStorage.setItem(k, "on"), key);
  await expect(page.locator("#sound")).toHaveAttribute("aria-pressed", "true");
  await silent(page);
  await peer.evaluate((k) => localStorage.removeItem(k), key);
  await expect(page.locator("#sound")).toHaveText("Enable sound");
  expect(await preference(peer)).toBeNull();
  await toggle(page, true);
  await peer.evaluate(() => localStorage.clear());
  await expect(page.locator("#sound")).toHaveText("Enable sound");
  expect(await preference(peer)).toBeNull();
  expect([...errors, ...peerErrors]).toEqual([]);
});

test("pageshow restores exact values and pagehide never saves a mute", async ({
  page,
}) => {
  const errors = await monitor(page);
  await page.goto("/");
  await page.evaluate(() => localStorage.setItem("minimidi.sound", "ON"));
  await page.reload();
  await expect(page.locator("#sound")).toHaveText("Enable sound");
  expect(
    await page.evaluate(() => localStorage.getItem("minimidi.sound")),
  ).toBe("ON");
  await page.evaluate(() => {
    localStorage.setItem("minimidi.sound", "on");
    window.dispatchEvent(
      new PageTransitionEvent("pageshow", { persisted: true }),
    );
  });
  await expect(page.locator("#sound")).toHaveText("Mute sound");
  expect(await page.evaluate(() => window.voices.length)).toBe(0);
  await page.click("#demo");
  await expect
    .poll(() =>
      page.evaluate(() => window.voices.some((a) => !a.paused && !a.muted)),
    )
    .toBe(true);
  await page.evaluate(() =>
    window.dispatchEvent(
      new PageTransitionEvent("pagehide", { persisted: true }),
    ),
  );
  await silent(page);
  expect(
    await page.evaluate(() => localStorage.getItem("minimidi.sound")),
  ).toBe("on");
  await page.evaluate(() =>
    window.dispatchEvent(
      new PageTransitionEvent("pageshow", { persisted: true }),
    ),
  );
  await expect(page.locator("dialog #sound")).toHaveText("Mute sound");
  await silent(page);
  await page.evaluate(() => {
    localStorage.setItem("minimidi.sound", "off");
    window.dispatchEvent(
      new PageTransitionEvent("pageshow", { persisted: true }),
    );
  });
  await expect(page.locator("dialog #sound")).toHaveText("Enable sound");
  expect(errors).toEqual([]);
});

for (const failure of ["access", "write"])
  test(
    "manual play and mute survive blocked storage " + failure,
    async ({ page }) => {
      const errors = await monitor(page);
      await page.addInitScript((mode) => {
        const deny = () => {
          throw new DOMException("Blocked", "SecurityError");
        };
        if (mode === "access")
          Object.defineProperty(window, "localStorage", { get: deny });
        else Storage.prototype.setItem = deny;
      }, failure);
      await page.goto("/#r90");
      await toggle(page, true);
      await page.evaluate(() => {
        window.dispatchEvent(new PageTransitionEvent("pagehide"));
        window.dispatchEvent(new PageTransitionEvent("pageshow"));
      });
      await expect(page.locator("#sound")).toHaveText("Mute sound");
      await page.click("#reedPlay");
      await signal(page);
      await mute(page);
      if (failure === "write") {
        const peer = await page.context().newPage();
        await peer.goto("/");
        await toggle(page, true);
        await page.click("#reedPlay");
        await signal(page);
        await peer.evaluate(() =>
          localStorage.setItem("minimidi.sound", "off"),
        );
        await expect(page.locator("#sound")).toHaveText("Enable sound");
        await silent(page);
      }
      expect(errors).toEqual([]);
    },
  );

test("the concert audition uses the pinned attacks, cancels pending strikes and changes banks silently", async ({
  page,
}) => {
  const errors = await monitor(page);
  await page.goto("/");
  await page.locator("#bankLink").press("Enter");
  const pads = page.locator("#bankPads button");
  await expect(pads).toHaveCount(10);
  await pads.first().press("Space");
  await expect(page.locator("#bankStatus")).toContainText("Enable sound");
  expect(await page.evaluate(() => window.outputs.length)).toBe(0);
  await toggle(page, true);
  // Hold resume until after the mute. Cancelling an unstarted source must
  // never throw or leak a previously requested hit upon the next opt-in.
  await page.evaluate(() => {
    const resume = AudioContext.prototype.resume;
    AudioContext.prototype.resume = function () {
      AudioContext.prototype.resume = resume;
      return new Promise(
        (resolve) => (window.releaseAudio = () => resolve(resume.call(this))),
      );
    };
  });
  await pads.first().click();
  await mute(page);
  await page.evaluate(() => window.releaseAudio());
  await toggle(page, true);
  expect(await page.evaluate(() => window.starts.length)).toBe(0);
  let count = 0;
  async function check(id, frames, rate, crc) {
    await id.press("Enter");
    ++count;
    await expect
      .poll(() => page.evaluate(() => window.starts.length))
      .toBe(count);
    expect(await lastChannels(page)).toEqual([[frames, rate, crc]]);
  }
  for (const [i, crc] of [
    "9df9b83b",
    "6c399ef2",
    "ad6b154b",
    "cb187e93",
  ].entries()) {
    await page.locator("#bankVelocity button").nth(i).click();
    await check(pads.first(), 4224, 24000, crc);
  }
  await check(pads.last(), 5568, 24000, "02e54042");
  await check(page.locator("#bankPlay"), 192000, 48000, "6117bb04");
  await signal(page);
  await page.click("#bankFlash");
  await silent(page);
  await expect(pads.last()).toBeDisabled();
  await expect(page.locator("#bankSize")).toContainText("332effb1");
  await check(pads.nth(8), 1344, 24000, "857c3895");
  await check(page.locator("#bankPlay"), 192000, 48000, "284622f2");
  await signal(page);
  await mute(page);
  await toggle(page, true);
  await silent(page);
  await page.click("#bankPlay");
  await signal(page);
  await page.click("#reedBack");
  await silent(page);
  expect(errors).toEqual([]);
});

test("card studio switches actual engines, stops on navigation and keeps device output offline", async ({
  page,
}) => {
  const errors = await monitor(page);
  await page.addInitScript(() => {
    navigator.requestMIDIAccess = () => {
      throw Error("Unexpected MIDI request");
    };
  });
  await page.goto("/");
  await page.click("#studioLink");
  await expect(page.locator('[data-engine="usb"]')).toHaveCount(0);
  await expect(page.locator("#r115")).not.toContainText("N8-C5");
  await page.click("#cardPlay");
  expect(await page.evaluate(() => window.starts.length)).toBe(0);
  await toggle(page, true);
  await page.click("#cardPlay");
  await signal(page);
  expect(await lastChannels(page)).toEqual([[96000, 48000, "df012e12"]]);
  await page.click('[data-engine="model"]');
  await silent(page);
  await page.click("#cardPlay");
  await signal(page);
  expect(await lastChannels(page)).toEqual([
    [96000, 48000, "8626e3cc"],
    [96000, 48000, "58859586"],
  ]);
  await mute(page);
  await toggle(page, true);
  await page.click("#cardPlay");
  await signal(page);
  await page.click("#reedBack");
  await silent(page);
  await page.click("#studioLink");
  await expect(page.locator("#cardCursor")).toBeHidden();
  await expect(page.locator("#cardPlay")).toBeEnabled();
  expect(errors).toEqual([]);
});

test("the USB reader renders both source formats, exposes misses and stops on changes", async ({
  page,
}) => {
  const errors = await monitor(page);
  await page.addInitScript(() => {
    navigator.requestMIDIAccess = () => {
      throw Error("unexpected MIDI request");
    };
  });
  await page.goto("/");
  await page.locator("#usbLink").press("Enter");
  await expect(page.locator("#usbMode")).toHaveText("Streaming");
  const values = page.locator("#usbMetrics dd");
  await expect(values).toHaveText([
    "1",
    "6,144 B",
    "148,206 B",
    "74",
    "0",
    "1",
  ]);
  await page.click("#usbPlay");
  await expect(page.locator("#usbStatus")).toContainText("Enable sound");
  await toggle(page, true);
  expect(await page.evaluate(() => window.starts.length)).toBe(0);
  const codes = [
    ["57d272a4", "57d272a4"],
    ["182da0b5", "182da0b5"],
    ["e74db124", "e74db124"],
    ["440fd378", "be6e08e4"],
  ];
  for (let f = 0; f < 2; ++f) {
    await page.locator("#usbSource button").nth(f).click();
    for (let i = 0; i < 4; ++i) {
      await page.locator("#usbList button").nth(i).click();
      await expect(page.locator("#usbMode")).toHaveText(
        ["Full preload", "Full preload", "Streaming", "Resident loop"][i],
      );
      await expect(values.nth(3)).toHaveText(i === 2 ? String(74 - f) : "0");
      await expect(values.nth(4)).toHaveText("0");
      await page.click("#usbPlay");
      await signal(page);
      expect(await lastChannels(page)).toEqual(
        codes[i].map((code) => [i < 2 ? 86400 : 192000, 48000, code]),
      );
      await expect(page.locator("#usbCursor")).toBeVisible();
    }
  }
  await mute(page);
  await expect(page.locator("#usbCursor")).toBeHidden();
  await page.locator("#usbList button").nth(2).click();
  for (const time of [68, 130]) {
    await page.getByText(time + " ms", { exact: true }).click();
    await expect(page.locator("#usbMode")).toHaveText("Stream gaps");
    await expect(values.nth(4)).not.toHaveText("0");
  }
  await page.getByText("68 ms", { exact: true }).click();
  await page.getByText("C3", { exact: true }).click();
  await expect(values.nth(4)).toHaveText("0");
  await page.getByText("C5", { exact: true }).click();
  await page.getByText("34 ms", { exact: true }).click();
  await expect(page.locator("#usbMode")).toHaveText("Stream gaps");
  await page.getByText("0 ms", { exact: true }).click();
  await expect(values.nth(4)).toHaveText("0");
  await toggle(page, true);
  await page.click("#usbPlay");
  await signal(page);
  await page.getByText("C4", { exact: true }).click();
  await silent(page);
  await page.click("#usbPlay");
  await signal(page);
  await page.click("#reedBack");
  await expect(page.locator("#library")).toBeVisible();
  await silent(page);
  expect(errors).toEqual([]);
});

test("R134 download contains only the four generated loose instruments and their sources", async ({
  page,
}) => {
  const { readFileSync } = await import("node:fs");
  const { unzipSync } = await import("fflate");
  const { labExample } = await import("../r134/originals.js");
  await page.goto("/#r134");
  const download = page.waitForEvent("download");
  await page.click("#usbDownload");
  const file = await download;
  expect(file.suggestedFilename()).toBe("R134-Lab.zip");
  const unpacked = unzipSync(readFileSync(await file.path()));
  const expected = labExample(readFileSync("LICENSE"));
  expect(Object.keys(unpacked).length).toBe(Object.keys(expected).length + 1);
  for (const [name, bytes] of Object.entries(expected)) {
    expect(Buffer.from(unpacked["R134-Lab/" + name]).equals(bytes), name).toBe(
      true,
    );
  }
});

test("Prepare reopens Dusk, follows the shared sound switch and exposes real cache misses", async ({
  page,
}) => {
  const errors = await monitor(page);
  await page.goto("/#r134");
  await page.locator('a[href="#r142"]').press("Enter");
  await expect(page.locator("#octSpace")).toContainText("272,373 B");
  await expect(page.locator("#octState0")).toContainText("1,215 missed blocks");
  await expect(page.locator("#octSave")).toBeDisabled();
  await page.selectOption("#octBudget", "192");
  await expect(page.locator("#octAdvice")).toContainText("Over budget");
  await expect(page.locator("#octMake")).toBeDisabled();
  await page.selectOption("#octBudget", "512");
  await page.click("#octMake");
  await expect(page.locator("#octState1")).toHaveText("No gaps");
  await expect(page.locator("#octRate1")).toHaveText(
    "C4 44,100 / C5 44,100 / C6 44,100 B/s",
  );
  await page.click("#octPlay0");
  await expect(page.locator("#octSound")).toContainText("Enable sound");
  await silent(page);
  await toggle(page, true);
  expect(await page.evaluate(() => window.starts.length)).toBe(0);
  await page.click("#octPlay1");
  await signal(page);
  const a = await lastChannels(page);
  await page.click("#octPlay0");
  await expect(page.locator("#octCursor1")).toBeHidden();
  await expect.poll(() => page.evaluate(() => window.starts.length)).toBe(2);
  expect(await lastChannels(page)).not.toEqual(a);
  await mute(page);
  await page.selectOption("#octScore", "1");
  await expect(page.locator("#octState1")).toHaveText("No gaps");
  await page.selectOption("#octScore", "2");
  await expect(page.locator("#octState1")).toContainText("missed blocks");
  await page.selectOption("#octSpeed", "0");
  await expect(page.locator("#octState1")).toHaveText("19 missed blocks");
  await page.selectOption("#octRolling", "7");
  await expect(page.locator("#octState1")).toHaveText("No gaps");
  await page.selectOption("#octRolling", "5");
  await page.selectOption("#octScore", "0");
  await page.selectOption("#octSpeed", "stall");
  await expect(page.locator("#octState1")).toHaveText("21 missed blocks");
  await page.selectOption("#octSpeed", "68");
  await page.selectOption("#octFormat", "slow");
  await expect(page.locator("#octSave")).toBeDisabled();
  await page.click("#octMake");
  await expect(page.locator("#octState1")).toHaveText("No gaps");
  await page.selectOption("#octKey", "84");
  await expect(page.locator("#octState1")).toHaveText("No gaps");
  await toggle(page, true);
  await page.click("#octPlay1");
  await signal(page);
  await page.locator('#r142 a[href="#r134"]').press("Enter");
  await silent(page);
  expect(errors).toEqual([]);
});

test("R142 local loose PCM24, SoundFont, stereo board hashes and moved export", async ({
  page,
}, info) => {
  const { mkdirSync, writeFileSync, readFileSync } = await import("node:fs");
  const { unzipSync } = await import("fflate");
  const { createHash } = await import("node:crypto");
  const { originals } = await import("../r142/sources.js");
  const { host, volume } = await import("../r142/host.js");
  const files = originals();
  const errors = await monitor(page);
  const traffic = [];
  page.on("request", (r) => {
    if (
      r.method() !== "GET" ||
      !["127.0.0.1", ""].includes(new URL(r.url()).hostname)
    )
      traffic.push(r.url());
  });
  await page.goto("/#r142");
  await expect(page.locator("#octMake")).toBeEnabled();
  await page.setInputFiles("#octFile", {
    name: "Private.sf2",
    mimeType: "application/octet-stream",
    buffer: Buffer.from(files.get("Light.sf2")),
  });
  await expect(page.locator("#octInfo")).toContainText("Wood");
  await page.fill("#octOrdinal", "3");
  await page.locator("#octOrdinal").press("Enter");
  await page.locator("#octOrdinal").blur();
  await expect(page.locator("#octInfo")).toContainText("Dusk");
  const dir = info.outputPath("Local");
  mkdirSync(dir, { recursive: true });
  writeFileSync(dir + "/TIDE.WAV", files.get("TIDE.WAV"));
  writeFileSync(dir + "/Tide.dspreset", files.get("Tide.dspreset"));
  await page.setInputFiles("#octFolder", dir);
  await expect(page.locator("#octInfo")).toContainText("Tide");
  await page.selectOption("#octFormat", "16");
  await page.click("#octMake");
  await expect(page.locator("#octState1")).toContainText("missed blocks");
  const sha = new Map(
    readFileSync("r142/sha256.txt", "utf8")
      .trim()
      .split("\n")
      .map((line) => line.split("  ").reverse()),
  );
  for (const tier of ["S", "U"]) {
    if (tier === "U") {
      await page.selectOption("#octFormat", "small");
      await page.click("#octMake");
      await expect(page.locator("#octState1")).toHaveText("No gaps");
    }
    const downloading = page.waitForEvent("download");
    await page.click("#octSave");
    const file = await downloading;
    expect(file.suggestedFilename()).toBe("Prepared.zip");
    const archive = unzipSync(readFileSync(await file.path()));
    const relocated = new Map();
    for (const [name, b] of Object.entries(archive)) {
      expect(name).toMatch(/^Prepared\//);
      if (!name.endsWith("/"))
        relocated.set(name.replace(/^Prepared\//, "Moved/Kit/"), b);
    }
    expect(relocated.size).toBe(4);
    let i = 0;
    for (const level of ["00", "12", "24"]) {
      const b = relocated.get("Moved/Kit/Waves/Level0" + ++i + ".wav");
      expect(createHash("sha256").update(b).digest("hex")).toBe(
        sha.get(tier + level + ".WAV"),
      );
    }
    const api = host(volume(relocated)),
      x = api.scan("Moved/Kit/Prepared.dspreset");
    expect(x.zones.map((z) => z.root)).toEqual([60, 72, 84]);
    expect(api.play(x, { key: 84 }).missing === 0).toBe(tier === "U");
  }
  await page.selectOption("#octScore", "6");
  await page.selectOption("#octCount", "2");
  await expect(page.locator("#octState1")).toContainText("missed blocks");
  await page.selectOption("#octScore", "7");
  await expect(page.locator("#octState1")).toHaveText("No gaps");
  expect(readFileSync(dir + "/TIDE.WAV").equals(files.get("TIDE.WAV"))).toBe(
    true,
  );
  await silent(page);
  expect(traffic).toEqual([]);
  expect(errors).toEqual([]);
});

test("R142 refuses unsupported or external mappings and can cancel a conversion", async ({
  page,
}, info) => {
  const { mkdirSync, writeFileSync } = await import("node:fs");
  const { instruments } = await import("../r134/originals.js");
  const errors = await monitor(page);
  await page.goto("/#r142");
  await expect(page.locator("#octMake")).toBeEnabled();
  await page.selectOption("#octSource", "2");
  await page.click("#octMake");
  await page.click("#octCancel");
  await expect(page.locator("#octStatus")).toContainText("Cancelled");
  await expect(page.locator("#octSave")).toBeDisabled();
  const dir = info.outputPath("Unsupported");
  mkdirSync(dir, { recursive: true });
  writeFileSync(dir + "/Dusk.wav", instruments()["Waves/Dusk.wav"]);
  writeFileSync(
    dir + "/Dusk.dspreset",
    '<DecentSampler><groups><group><sample path="Dusk.wav" loopCrossfade="7"/></group></groups></DecentSampler>',
  );
  await page.setInputFiles("#octFolder", dir);
  await expect(page.locator("#octStatus")).toContainText(
    "Mapping needs review",
  );
  await expect(page.locator("#octMake")).toBeDisabled();
  writeFileSync(
    dir + "/Dusk.dspreset",
    '<DecentSampler><groups><group><sample path="https://invalid.invalid/a.wav"/></group></groups></DecentSampler>',
  );
  await page.setInputFiles("#octFolder", dir);
  await expect(page.locator("#octStatus")).toContainText("R134");
  await expect(page.locator("#octSave")).toBeDisabled();
  await page.selectOption("#octSource", "0");
  await expect(page.locator("#octMake")).toBeEnabled();
  expect(errors).toEqual([]);
});

test("PiZero results play the generated reference and distinguish failed trials", async ({
  page,
}) => {
  const errors = await monitor(page);
  await page.goto("/");
  await page.locator("#piLink").press("Enter");
  await page.selectOption("#piProfile", "4");
  await page.getByRole("button", { name: "Tide, 2 notes, missed" }).click();
  await expect(page.locator("#piStatus")).toContainText("0 of 3 clean");
  await page.click("#piPlay");
  await expect(page.locator("#piHint")).toContainText("Enable sound");
  await silent(page);
  await toggle(page, true);
  await page.click("#piPlay");
  await signal(page);
  await page.getByRole("button", { name: "Straight, 1 note, clean" }).click();
  await silent(page);
  await expect(page.locator("#piNotes")).toHaveText("MIDI 60");
  await page.click("#piPlay");
  await signal(page);
  await mute(page);
  await expect(page.locator("#piPlay")).toContainText("Play");
  await page.selectOption("#piProfile", "5");
  await page.getByRole("button", { name: "Dense, 4 notes, missed" }).click();
  await expect(page.locator("#piNotes")).toHaveText("MIDI 60 · 72 · 84 · 55");
  await expect(page.locator("#piNumbers")).not.toContainText("NaN");
  await page.selectOption("#piProfile", "3");
  await page.getByRole("button", { name: "Dense, 10 notes, clean" }).click();
  await expect(page.locator("#piNotes")).toContainText("79 · 84 · 90");
  await page.locator('#r139 a[href="#r142"]').press("Enter");
  await expect(page.locator("#octTitle")).toBeVisible();
  expect(errors).toEqual([]);
});

test("Studio146 estimates memory and explains the PIO conflict", async ({
  page,
}) => {
  await page.goto("/#r146");
  const output = page.locator(".travelBudget output");
  await expect(output).toContainText("5,096 B above reserve");
  await page.selectOption("#r146role", "Follower");
  await expect(output).toContainText("Over budget");
  await page.check("#r146host");
  await expect(output).toContainText("PIO conflict");
  await page.selectOption("#r146role", "Local");
  await expect(output).toContainText("above reserve");
});
