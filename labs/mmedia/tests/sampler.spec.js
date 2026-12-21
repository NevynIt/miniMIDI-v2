import { test, expect } from "@playwright/test";
import { readFileSync } from "node:fs";
test("prepare, play both formats, save a set and reopen it in a narrow window", async ({
  page,
}) => {
  const errors = [];
  page.on("pageerror", (e) => errors.push(e.message));
  await page.addInitScript(() => {
    window.peak = 0;
    const start = AudioBufferSourceNode.prototype.start;
    AudioBufferSourceNode.prototype.start = function (...args) {
      if (this.buffer?.length === 512 && this.buffer.numberOfChannels === 2)
        window.peak = Math.max(
          window.peak,
          ...this.buffer.getChannelData(0).map(Math.abs),
        );
      return start.apply(this, args);
    };
  });
  await page.goto("/");
  await page.click("#demo");
  await page.click("#closePlay");
  await page.click("#sound");
  const prepare = page.locator(".samplePrepare");
  await expect(prepare).toHaveCount(3);
  for (let i = 0; i < 2; i++) {
    await prepare.nth(i).click();
    if (i === 0) {
      await page.locator(".sRange:not(.sPolicy) summary").click();
      await page.fill("#sLo", "72");
      await page.fill("#sHi", "60");
      await page.click("#sMake");
      await expect(page.locator(".sStatus")).toContainText("MIDI key range");
      await page.fill("#sLo", "60");
      await page.fill("#sHi", "77");
      await page.locator(".sRange:not(.sPolicy) summary").click();
    }
    await page.click("#sMake");
    await expect(page.locator("#sReady")).toBeVisible();
    await expect(page.locator("#sBudget")).toContainText("fits A");
    await page.evaluate(() => (window.peak = 0));
    await page.keyboard.down("a");
    await expect
      .poll(() => page.evaluate(() => window.peak))
      .toBeGreaterThan(0.001);
    await page.keyboard.up("a");
    await page.click(".sPolicy summary");
    await page.fill("#sLimit", "6");
    await page.locator("#sLimit").blur();
    await page.selectOption("#sRate", "800");
    await page.click(".sPolicy summary");
    await page.click("#sWet");
    await page.click("#sPlay");
    await expect(page.locator("#sVoice")).toContainText("region");
    await page.click("#sAdd");
    if (process.env.SAMPLER_SCREEN)
      await page.screenshot({
        path: process.env.SAMPLER_SCREEN + "/desktop.png",
      });
    if (i === 1) {
      const download = page.waitForEvent("download");
      await page.click("#sSet");
      const bytes = readFileSync(await (await download).path());
      expect(bytes.length).toBeLessThan(1024);
      await page.setViewportSize({ width: 350, height: 850 });
      await page.locator("#sFile").setInputFiles({
        name: "keys.mmi",
        mimeType: "application/octet-stream",
        buffer: bytes,
      });
      await expect(page.locator("#sPreset option")).toHaveCount(2);
      await page.selectOption("#sPreset", "1");
      await page.evaluate(() => {
        window.fakeKeys = {};
        Object.defineProperty(navigator, "requestMIDIAccess", {
          configurable: true,
          value: async () => ({
            inputs: new Map([["keyboard", window.fakeKeys]]),
          }),
        });
      });
      await page.click("#sMidi");
      await expect(page.locator("#sMidi")).toHaveText("MIDI on");
      await page.evaluate(() =>
        window.fakeKeys.onmidimessage({ data: [192, 0] }),
      );
      await expect(page.locator("#sPreset")).toHaveValue("0");
      await page.evaluate(() =>
        window.fakeKeys.onmidimessage({ data: [192, 1] }),
      );
      await expect(page.locator("#sPreset")).toHaveValue("1");
      await page.click("#sMidi");
      await expect(page.locator("#sReady")).toBeVisible();
      await page.keyboard.press("a");
      await expect(page.locator("#sVoice")).toContainText("C4");
      expect(
        await page
          .locator(".sampleLab")
          .evaluate((e) => e.scrollWidth <= e.clientWidth + 1),
      ).toBe(true);
      if (process.env.SAMPLER_SCREEN)
        await page.screenshot({
          path: process.env.SAMPLER_SCREEN + "/phone.png",
        });
      bytes[24] ^= 1;
      await page.locator("#sFile").setInputFiles({
        name: "bad.mmi",
        mimeType: "application/octet-stream",
        buffer: bytes,
      });
      await expect(page.locator(".sStatus")).toContainText("Invalid");
    }
    await page.click("#sClose");
  }
  expect(errors).toEqual([]);
});
test("sidecar validation and musical regions on the real WASM voice", async ({
  page,
}) => {
  await page.goto("/");
  for (const name of ["samples.js", "indexer.js"]) {
    const src = readFileSync("src/" + name, "utf8");
    await page.addScriptTag({
      content: src
        .replaceAll("export async", "async")
        .replaceAll("export function", "function"),
    });
  }
  const b64 = readFileSync("src/sampler-wasm.js", "utf8").split("'")[1];
  const result = await page.evaluate(async (encoded) => {
    const notePath = "Samples/Pack/Loose.dspreset",
      wavPath = "Samples/Audio/A.wav";
    const audio = new Uint8Array(48000);
    for (let i = 0; i < audio.length; i++) audio[i] = (i * 51 + 4) & 255;
    const content = wave(audio);
    // Odd-length JUNK chunk with pad byte between the WAVE type and fmt.
    const padded = new Uint8Array(content.length + 12);
    padded.set(content.subarray(0, 12));
    padded.set([74, 85, 78, 75, 3, 0, 0, 0, 4, 5, 6, 0], 12);
    padded.set(content.subarray(12), 24);
    new DataView(padded.buffer).setUint32(4, padded.length - 8, true);
    const asset = new File([padded], "A.wav");
    const xml =
      '<DecentSampler><groups rootNote="60" loNote="60" hiNote="72" release=".01"><group hiVel="63" seqMode="round_robin" seqLength="2"><sample path="../Audio/A.wav" seqPosition="1"/><sample path="../Audio/A.wav" seqPosition="2" tuning="12"/></group><group loVel="64"><sample path="../Audio/A.wav" loopEnabled="true" loopStart="10" loopEnd="73"/><sample path="../Audio/A.wav" trigger="release"/></group></groups></DecentSampler>';
    const sources = (str, assetFile = asset) =>
      new Map([
        [notePath, new File([str], "Loose.dspreset")],
        [wavPath, assetFile],
      ]);
    const pack = await prepare(sources(xml), notePath);
    const errors = [];
    async function reject(fn) {
      try {
        await fn();
      } catch (e) {
        errors.push(e.message);
      }
    }
    await reject(() =>
      prepare(sources(xml.replace("../Audio/", "../../../")), notePath),
    );
    await reject(() =>
      prepare(
        sources(xml.replace('loopStart="10"', 'loopStart="80"')),
        notePath,
      ),
    );
    await reject(() =>
      prepare(
        sources(xml, new File([padded.slice(0, -100)], "A.wav")),
        notePath,
      ),
    );
    await reject(() =>
      reopen(pack.bytes, new Map([[notePath, pack.sources[0].file]])),
    );
    const altered = padded.slice();
    altered[8192] ^= 1;
    await reject(() =>
      reopen(pack.bytes, sources(xml, new File([altered], "A.wav"))),
    );
    const range = keyRange(pack, 62, 64);
    const set = palette([pack, range]);
    const moved = await reopen(
      pack.bytes,
      sources(xml, new File([padded], "A.wav")),
    );
    const vm = (
      await WebAssembly.instantiate(
        Uint8Array.from(atob(encoded), (c) => c.charCodeAt(0)),
      )
    ).instance.exports;
    vm._initialize();
    new Uint8Array(vm.memory.buffer, vm.image(), pack.bytes.length).set(
      pack.bytes,
    );
    if (!vm.load(pack.bytes.length, 0, 8, 1)) throw Error("rejected index");
    const zones = [];
    function on(k, v) {
      vm.send(144, k, v);
      zones.push(vm.active() ? vm.region() : -1);
    }
    function stop() {
      vm.send(128, 60, 0);
    }
    on(59, 63);
    on(60, 63);
    stop();
    on(60, 63);
    stop();
    on(60, 64);
    vm.send(176, 64, 127);
    stop();
    zones.push(vm.region());
    vm.send(176, 64, 0);
    zones.push(vm.region());
    const reads = [];
    for (let j = 0; j < 90; j++) {
      let addr;
      for (let k = 0; k < 64 && (addr = vm.need()); k++) {
        const [file, pos, n] = new Uint32Array(vm.memory.buffer, addr, 3);
        reads.push(pos);
        if (n > 2048 || pos < 56 || pos + n > padded.length)
          throw Error("invalid sample range");
        new Uint8Array(vm.memory.buffer, vm.scratch(), n).set(
          await read(moved.sources[file].file, pos, n),
        );
        if (!vm.supply(n)) throw Error("bad transfer");
      }
      vm.render(0);
    }
    const clean = (await read(asset, 0, asset.size)).every(
      (v, i) => v === padded[i],
    );
    return {
      clean,
      selection: [
        range.presets[0].zones.length,
        range.presets[0].zones[0].lo,
        range.presets[0].zones[0].hi,
        set.sources.length,
        set.presets[1].program,
      ],
      errors,
      zones,
      reads: reads.length,
      offset: pack.presets[0].zones[0].offset,
      bytes: pack.bytes.length,
      active: vm.active(),
    };
  }, b64);
  expect(result.selection).toEqual([4, 62, 64, 2, 1]);
  expect(result.clean).toBe(true);
  expect(result.zones).toEqual([-1, 0, 1, 2, 2, 3]);
  expect(result.errors).toHaveLength(5);
  expect(result.reads).toBeGreaterThan(1);
  expect(result.offset).toBe(56);
  expect(result.bytes).toBeLessThan(512);
});
