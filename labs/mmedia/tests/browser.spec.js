import { test, expect } from "@playwright/test";
import { sf, wav, xml } from "./fixture.js";
import { mkdtempSync, writeFileSync, mkdirSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
test("catalog, directory fallback, keyboard, and comparison", async ({
  page,
}) => {
  const errors = [];
  page.on("response", (r) => {
    if (r.status() >= 400) errors.push(r.url());
  });
  page.on("pageerror", (e) => errors.push(e.message));
  page.on("console", (m) => {
    if (m.type() === "error") console.log(m.text());
  });
  await page.addInitScript(() =>
    Object.defineProperty(window, "showDirectoryPicker", { value: undefined }),
  );
  await page.goto("/");
  await expect(page.locator("article")).toHaveCount(87);
  await page.locator("#search").fill("Alaska");
  await expect(page.locator("article:visible")).toHaveCount(1);
  const root = mkdtempSync(join(tmpdir(), "media-lab-")),
    dir = join(root, "Bell.dsbundle");
  try {
    mkdirSync(dir);
    writeFileSync(
      join(root, "library.json"),
      JSON.stringify({
        version: 1,
        instruments: [
          { path: "Bell.dsbundle", name: "Lab bell", credit: "Test studio" },
        ],
      }),
    );
    writeFileSync(join(dir, "tone.wav"), wav);
    for (const x of ["Bright", "Soft"])
      writeFileSync(join(dir, x + ".dspreset"), xml);
    for (const x of ["One", "Two"]) writeFileSync(join(root, x + ".sf2"), sf);
    await page.locator("#files").setInputFiles(root);
    await expect(page.locator(".coverPlay")).toHaveCount(3);
    await page.locator(".coverPlay").first().click();
    await expect(page.locator("#instrument")).toHaveText("Lab bell");
    await expect(page.locator("#patchLabel")).toHaveText("Bright");
    await expect(page.locator("#voice")).toContainText("Enable sound");
    await page.locator("#sound").click();
    await expect(page.locator("#keys .lit")).toHaveCount(0);
    await page.locator("#riff").click();
    await expect(page.locator("#voice")).toContainText("tone.wav");
    await page.keyboard.press("ArrowRight");
    await expect(page.locator("#patchLabel")).toHaveText("Soft");
    await page.keyboard.press("ArrowRight");
    await expect(page.locator("#patchLabel")).toContainText("Lab sine");
    await page.keyboard.press("ArrowLeft");
    await expect(page.locator("#patchLabel")).toHaveText("Soft");
    await page.locator("#closePlay").click();
    await page.locator("#toggle").click();
    await page.locator("#abPlay").click();
    await expect(page.locator("#abStatus")).toContainText("Hearing");
    await page.locator(".abSide").last().click();
    await expect(page.locator("#abStatus")).toContainText("Two.sf2");
    await expect
      .poll(() => page.locator("#timeline").evaluate((e) => +e.value))
      .toBeGreaterThan(0);
    await page.locator("#abStop").click();
    expect(errors).toEqual([]);
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});
test("read-only handle picker, incomplete bundles and custom MIDI", async ({
  page,
}) => {
  await page.addInitScript(() => {
    window.showDirectoryPicker = async (options) => {
      if (options.mode !== "read") throw Error("Requires read-only mode");
      return {
        async *values() {
          yield {
            kind: "directory",
            name: "Custom",
            async *values() {
              for (const [name, value] of [
                ["Bad.sf2", "bad"],
                ["Incomplete.dspreset", "<DecentSampler/>"],
                ["Song.mid", "test"],
              ]) {
                yield {
                  kind: "file",
                  name,
                  getFile: async () => new File([value], name),
                };
              }
            },
          };
        },
      };
    };
  });
  await page.goto("/");
  await page.locator("#folder").click();
  await expect(page.locator("article")).toHaveCount(2);
  await expect(page.locator(".warning")).toHaveCount(2);
  await expect(page.locator(".coverPlay")).toHaveCount(0);
  await expect(page.locator("#song option")).toHaveCount(4);
});

test("play demo with no card, release notes, switch banks and return to the catalog", async ({
  page,
}) => {
  const unexpected = [];
  page.on("pageerror", (e) => unexpected.push(e.message));
  page.on("request", (r) => {
    if (r.url().startsWith("blob:") || r.url().startsWith("data:")) return;
    if (
      r.method() !== "GET" ||
      !/^http:\/\/127\.0\.0\.1:4179\/(?:assets\/[^/]+|soundfonts-[012]\.png)?$/.test(
        r.url(),
      )
    )
      unexpected.push(r.url());
  });
  // Tee the final mix into a meter to detect a silently running sequencer.
  await page.addInitScript(() => {
    const connect = AudioNode.prototype.connect;
    AudioNode.prototype.connect = function (node, ...args) {
      if (node === this.context.destination) {
        window.meter = this.context.createAnalyser();
        connect.call(this, window.meter);
      }
      return connect.call(this, node, ...args);
    };
  });
  const peak = () =>
    page.evaluate(() => {
      const a = window.meter;
      if (!a) return 0;
      const pcm = new Float32Array(a.fftSize);
      a.getFloatTimeDomainData(pcm);
      return Math.max(...pcm.map(Math.abs));
    });
  await page.goto("/");
  await expect(
    page.getByRole("link", { name: "miniMIDI Labs" }),
  ).toHaveAttribute("href", "/minimidi");
  await page.getByRole("button", { name: "Enable sound" }).click();
  await page.getByRole("button", { name: "Play demo" }).click();
  await expect(page.locator("#instrument")).toHaveText("Glass Bells");
  await expect(page.locator("#voice")).toContainText("Bright.wav");
  await page.keyboard.press("Space");
  await expect(page.locator("#keys .lit")).toHaveCount(0);
  await page.locator("#patchQuery").fill("Soft");
  await page.keyboard.press("Enter");
  await page.keyboard.press("a");
  await expect(page.locator("#voice")).toContainText("Soft.wav");
  await page.locator("#sample").selectOption({ index: 0 });
  expect(await page.locator("audio").evaluate((a) => a.paused)).toBe(true);
  await page.click("#samplePlay");
  await expect
    .poll(() => page.locator("audio").evaluate((a) => a.currentTime))
    .toBeGreaterThan(0);
  await page.getByRole("button", { name: "Open Cloud Keys" }).click();
  await expect(page.locator("#patchLabel")).toContainText("Cloud Keys");
  await page.keyboard.down("s");
  await expect.poll(peak).toBeGreaterThan(0.0001);
  await page.keyboard.up("s");
  await page.locator("#closePlay").click();
  await page.locator("#toggle").click();
  await page.locator("#abPlay").click();
  await expect(page.locator("#abStatus")).toContainText("Cloud Keys");
  await expect.poll(peak).toBeGreaterThan(0.0001);
  await page.locator(".abSide").last().click();
  await expect(page.locator("#abStatus")).toContainText("Copper Pluck");
  await expect.poll(peak).toBeGreaterThan(0.0001);
  await page.locator("#abPlay").click();
  await expect(page.locator("#abPlay")).toContainText("Play");
  await page.locator("#abStop").click();
  await expect.poll(peak).toBe(0);
  await page.locator("#reset").click();
  await expect(page.locator("article:visible")).toHaveCount(87);
  expect(unexpected).toEqual([]);
});

test("cancel the picker, filter, use simulated MIDI sustain and disconnect", async ({
  page,
}) => {
  await page.addInitScript(() => {
    window.showDirectoryPicker = async () => {
      throw new DOMException("Canceled", "AbortError");
    };
    window.inputPort = {
      id: "keys",
      name: "Test keys",
      async open() {},
      async close() {},
    };
    navigator.requestMIDIAccess = async () => ({
      inputs: new Map([["keys", window.inputPort]]),
    });
  });
  await page.goto("/");
  await page.locator("#folder").click();
  await expect(page.locator("#progress")).toContainText("75 SoundFonts");
  await page.getByRole("button", { name: "Pianos 3" }).click();
  await expect(page.locator("article:visible")).toHaveCount(3);
  await page.locator("#search").fill("Alaska");
  await expect(page.locator("#empty")).toBeVisible();
  await page.getByRole("button", { name: "All", exact: true }).click();
  await expect(page.locator("article:visible")).toHaveCount(1);
  await page.locator("#demo").click();
  await page.locator("#sound").click();
  await page.locator("#silence").click();
  await page.locator("#connectMidi").click();
  await expect(page.locator("#midiState")).toContainText("Ready");
  await page.evaluate(() => {
    for (const data of [
      [144, 60, 90],
      [176, 64, 127],
      [128, 60, 0],
    ])
      window.inputPort.onmidimessage({ data });
  });
  await expect(page.locator("#keys .lit")).toHaveCount(1);
  await page.evaluate(() =>
    window.inputPort.onmidimessage({ data: [176, 64, 0] }),
  );
  await expect(page.locator("#keys .lit")).toHaveCount(0);
  await page.evaluate(() => {
    for (const data of [
      [144, 60, 90],
      [176, 64, 127],
      [128, 60, 0],
    ])
      window.inputPort.onmidimessage({ data });
  });
  await expect(page.locator("#keys .lit")).toHaveCount(1);
  await page.locator("#sound").press("Space");
  await expect(page.locator("#keys .lit")).toHaveCount(0);
  await page.evaluate(() =>
    window.inputPort.onmidimessage({ data: [144, 60, 90] }),
  );
  await expect(page.locator("#keys .lit")).toHaveCount(0);
  await page.locator("#connectMidi").click();
  await expect(page.locator("#midiPorts")).toBeHidden();
});
