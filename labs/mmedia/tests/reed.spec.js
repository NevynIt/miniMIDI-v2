import { test, expect } from "@playwright/test";
import { unzipSync } from "fflate";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { tmpdir } from "node:os";
import { openInstrument } from "../r90/instrument.js";
import reference from "../r90/manifest.json" with { type: "json" };
import edited from "../r90/results/state.json" with { type: "json" };

async function download(page, id) {
  const next = page.waitForEvent("download");
  await page.locator("#" + id).click();
  return readFileSync(await (await next).path());
}
async function fit(page) {
  for (const frame of page.frames()) {
    const [x, y] = await frame.evaluate(() => [
      document.documentElement.scrollWidth - innerWidth,
      document.documentElement.scrollHeight - innerHeight,
    ]);
    expect(x).toBeLessThanOrEqual(0);
    if (frame !== page.mainFrame()) expect(y).toBeLessThanOrEqual(0);
  }
}
test("R90 keeps one digital instrument across card moves, APC steps, page removal and rejected loads", async ({
  page,
}) => {
  const errors = [];
  page.on("pageerror", (e) => errors.push(e.message));
  await page.addInitScript(() => {
    window.AudioContext = class {
      constructor() {
        throw Error("Audio requested");
      }
    };
    navigator.requestMIDIAccess = () => {
      throw Error("MIDI requested");
    };
  });
  await page.goto("/");
  await page.locator("#reedLink").click();
  const ui = page.frameLocator("#reedFrame");
  const check = page.locator("#reedChecksum");
  const saved = page.locator("#reedRevision");
  const status = page.locator("#reedStatus");
  await expect(check).toContainText("38df0953");
  await expect(ui.locator("#rev")).toHaveText("REV 1");
  await expect(page.locator("a.brand")).toBeInViewport();
  await fit(page);
  await ui.getByRole("slider", { name: "Drive" }).press("ArrowRight");
  await expect(page.locator("#reedSteps output").first()).toHaveText("92");
  await expect(page.locator("#reedMove")).toBeDisabled();
  await expect(check).toContainText("42465b4e");
  await page.getByLabel("Increase Tone").click();
  await expect(ui.getByRole("slider", { name: "Tone" })).toHaveValue("48");
  await page.click("#reedSave");
  await expect(saved).toHaveText("Rev 3 · Saved");
  await page.click("#reedMove");
  await expect(page.locator("#reedRoot")).toContainText("NIGHT KEYS");
  await expect(check).toContainText("31efdbd0");
  await page.click("#reedToggle");
  await expect(ui.locator("#heat")).toHaveValue("92");
  await expect(ui.locator("#tone")).toHaveValue("48");
  await expect(check).toContainText("31efdbd0");
  await fit(page);
  await ui.locator("#level").press("ArrowRight");
  await expect(saved).toContainText("Rev 4 · Edited");
  await page.click("#reedSave");
  await page.click("#reedToggle");
  await expect(ui.getByRole("slider", { name: "Level" })).toHaveValue("81");
  await expect(check).toContainText("ec93d379");
  const state = await download(page, "reedExport");
  expect(JSON.parse(state)).toEqual(edited);
  await page.click("#reedChecks summary");
  for (const [id, message] of [
    ["Sample", "Changed Keys/Reed.sf2"],
    ["Version", "Unsupported package version"],
    ["Path", "Invalid relative path"],
  ]) {
    await page.click("#reed" + id);
    await expect(status).toContainText(message);
    await expect(status).toContainText("Previous values kept");
    await expect(check).toContainText("ec93d379");
  }
  await ui.getByRole("button", { name: "Brass" }).click();
  await expect(check).toContainText("cae3fdf7");
  await page.click("#reedReload");
  await expect(check).toContainText("ec93d379");
  const field = page.locator("#reedFile");
  await field.setInputFiles({
    name: "broken.json",
    mimeType: "application/json",
    buffer: Buffer.from("{}"),
  });
  await expect(status).toContainText("Invalid Reed state");
  await page.getByLabel("Decrease Tone").click();
  await expect(check).not.toContainText("ec93d379");
  await field.setInputFiles({
    name: "state.json",
    mimeType: "application/json",
    buffer: state,
  });
  await expect(check).toContainText("ec93d379");
  await expect(saved).toHaveText("Rev 4 · Saved");
  for (const kind of ["Full", "Minimal"]) {
    const data = unzipSync(await download(page, "reed" + kind));
    expect(Object.keys(data)).toHaveLength(kind === "Full" ? 11 : 10);
    const unit = await openInstrument(
      (path) => data["NIGHT KEYS/" + path],
      reference,
    );
    expect(unit.snapshot()).toEqual(edited);
    expect(!!unit.page).toBe(kind === "Full");
  }
  await page.click("#reedBack");
  await expect(page.locator("#r90")).toBeHidden();
  await expect(page.locator("#library")).toBeVisible();
  await page.route("**/minimidi", (route) =>
    route.fulfill({ contentType: "text/html", body: "Labs" }),
  );
  for (const action of ["enter", "click"]) {
    await page.goto("/#r90");
    const brand = page.getByRole("link", { name: "miniMIDI Labs" });
    if (action === "enter") await brand.press("Enter");
    else await brand.locator("svg").click();
    await expect(page).toHaveURL(/\/minimidi$/);
  }
  expect(errors).toEqual([]);
});

test("R90 mobile view and standalone editors exchange state without a server", async ({
  page,
}) => {
  const dir = mkdtempSync(join(tmpdir(), "reed-"));
  const errors = [];
  page.on("pageerror", (e) => errors.push(e.message));
  try {
    await page.setViewportSize({ width: 350, height: 760 });
    await page.goto("/#r90");
    await expect(page.locator("#reedChecksum")).toContainText("38df0953");
    for (const width of [320, 470, 500, 851, 350]) {
      await page.setViewportSize({ width, height: 760 });
      await fit(page);
    }
    const zipped = unzipSync(await download(page, "reedFull"));
    await page.click("#reedToggle");
    await expect(page.frameLocator("iframe").locator("#r")).toHaveText("1");
    await fit(page);
    const small = await download(page, "reedTiny");
    expect(small.equals(readFileSync("r90/tiny.html"))).toBeTruthy();
    const local = async (name, data) => {
      const path = join(dir, name);
      writeFileSync(path, data);
      await page.goto(pathToFileURL(path).href);
      await expect(
        page.getByRole("link", { name: "miniMIDI Labs" }),
      ).toHaveAttribute("href", "/minimidi");
      await fit(page);
    };
    await local("EDITOR.HTM", zipped["REED/EDITOR.HTM"]);
    await page.locator("#file").setInputFiles("r90/results/state.json");
    await expect(page.locator("#rev")).toHaveText("REV 4");
    await page.getByRole("slider", { name: "Level" }).press("ArrowRight");
    const state = JSON.parse(await download(page, "save"));
    expect(state).toEqual({ ...edited, revision: 5, level: 82 });
    await local("REED.HTM", small);
    await page.locator("#t").fill(JSON.stringify(state));
    await page.locator("#t").press("Tab");
    await expect(page.locator("#level")).toHaveValue("82");
    await page.locator("#tone").press("ArrowLeft");
    expect(JSON.parse(await page.locator("#t").inputValue())).toEqual({
      ...state,
      revision: 6,
      tone: 47,
    });
    expect(errors).toEqual([]);
  } finally {
    rmSync(dir, { recursive: true });
  }
});
