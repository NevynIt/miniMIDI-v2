import { test, expect } from "@playwright/test";
import { unzipSync } from "fflate";
import { tmpdir } from "node:os";
import { join } from "node:path";
import {
  mkdtempSync,
  readFileSync,
  renameSync,
  writeFileSync,
  rmSync,
} from "node:fs";
import { readPack, writePack } from "../r46/pack.mjs";

test("NIGHT 8 plays only on request, exports the portable reference and catches a stale kick", async ({
  page,
}) => {
  const errors = [];
  page.on("pageerror", (e) => errors.push(e.message));
  await page.addInitScript(() => {
    window.starts = [];
    const start = AudioBufferSourceNode.prototype.start;
    AudioBufferSourceNode.prototype.start = function (...args) {
      const buf = this.buffer;
      if (buf)
        window.starts.push([
          buf.numberOfChannels,
          buf.length,
          buf.sampleRate,
          buf.getChannelData(0).findIndex((n) => n !== 0),
        ]);
      return start.apply(this, args);
    };
  });
  const dir = mkdtempSync(join(tmpdir(), "night8-"));
  try {
    await page.goto("/#r46");
    await expect(page.locator("#nightCheck")).toBeVisible();
    await expect(page.locator(".nightScore rect")).toHaveCount(130);
    expect(await page.evaluate(() => window.starts)).toEqual([]);
    await page.getByRole("button", { name: "Play NIGHT 8" }).click();
    expect(await page.evaluate(() => window.starts)).toEqual([]);
    await expect(page.locator("#nightStatus")).toContainText("Enable sound");
    await page.locator("#sound").press("Enter");
    expect(await page.evaluate(() => window.starts)).toEqual([]);
    await page.getByRole("button", { name: "Play NIGHT 8" }).click();
    await expect(page.locator("#nightCursor")).toBeVisible();
    expect(await page.evaluate(() => window.starts)).toEqual([
      [2, 737280, 48000, 11530],
    ]);
    await page.getByRole("button", { name: "Stop NIGHT 8" }).click();
    await expect(page.locator("#nightCursor")).toBeHidden();
    async function download(id) {
      const next = page.waitForEvent("download");
      await page.locator(id).click();
      return readFileSync(await (await next).path());
    }
    const archive = unzipSync(await download("#nightDownload"));
    const root = join(dir, "NIGHT 8");
    await writePack(root);
    const files = readPack(root);
    expect(Object.keys(archive)).toHaveLength(files.size);
    for (const [path, file] of files)
      expect(
        Buffer.from(archive["NIGHT 8/" + path]).equals(
          Buffer.from(await file.arrayBuffer()),
        ),
        path,
      ).toBe(true);
    expect(
      (await download("#nightManifest")).equals(
        readFileSync(join(root, "manifest.json")),
      ),
    ).toBe(true);

    const moved = join(dir, "JAZZ 90");
    renameSync(root, moved);
    const picker = page.locator("#nightFiles");
    await picker.setInputFiles(moved);
    await expect(page.locator("#nightStatus")).toContainText(
      "All 12 sample sources match",
    );
    const path = join(moved, "Kit/Hits/Kick.wav");
    const kick = readFileSync(path);
    kick[128] ^= 1;
    writeFileSync(path, kick);
    await picker.setInputFiles(moved);
    await expect(page.locator("#nightStatus")).toHaveText(
      "Changed file · Kit/Hits/Kick.wav",
    );
    await page.setViewportSize({ width: 350, height: 800 });
    expect(
      await page.evaluate(() => document.documentElement.scrollWidth),
    ).toBe(350);
    await page.locator("#toggle").click();
    await expect(page.locator("#r46")).toBeHidden();
    expect(errors).toEqual([]);
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
});

test("the concert ZIP matches both release images and rejects a damaged copy locally", async ({
  page,
}) => {
  await page.goto("/#r98");
  const next = page.waitForEvent("download");
  await page.click("#bankZip");
  const files = unzipSync(readFileSync(await (await next).path()));
  for (const name of [
    "stage/BANK.BIN",
    "flash/BANK.BIN",
    "stage/LICENSE.TXT",
    "vectors.json",
  ])
    expect(Buffer.from(files[name]).equals(readFileSync("r98/" + name))).toBe(
      true,
    );
  expect(
    Buffer.from(files["flash/LICENSE.TXT"]).equals(readFileSync("LICENSE")),
  ).toBe(true);
  async function check(buffer, message) {
    await page
      .locator("#bankUpload")
      .setInputFiles({
        name: "BANK.BIN",
        mimeType: "application/octet-stream",
        buffer,
      });
    await expect(page.locator("#bankResult")).toContainText(message);
  }
  const sd = Buffer.from(files["stage/BANK.BIN"]);
  await check(sd, "Exact match for the SD");
  await check(
    Buffer.from(files["flash/BANK.BIN"]),
    "Exact match for the flash",
  );
  sd[400] ^= 1;
  await check(sd, "rejected (crc)");
  await check(Buffer.alloc(65537), "rejected (size)");
  await expect(page.locator("#bankSD")).toHaveAttribute("aria-pressed", "true");
});
