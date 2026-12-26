const state = () => page.evaluate(() => JSON.parse(Crossing.snapshot())[0]);
const cmd = (...args) =>
  page.evaluate((list) => {
    for (const v of list) assertCmd(v);
    function assertCmd(v) {
      if (!Crossing.act(...v)) throw Error("refused " + v);
    }
  }, args);
const wait = (ms) => page.waitForTimeout(ms);
assert.deepEqual(await page.evaluate(() => misses), []);
await click("nav button:nth-child(2)");
await page.selectOption("#page", "4");
await wait(200);
await click("#copy");
await click("#padGrid button:nth-child(3)");
await wait(170);
await click("#paste");
await click("#padGrid button:nth-child(11)");
await click("#gridView");
await click("#labels");
await click("#wide");
await wait(230);
console.log("Fullscreen", await page.evaluate(() => !!document.fullscreenElement));
await click("#wide");
await page.selectOption("#page", "9");
await wait(240);
const knob = page.locator("apc-key-25 .knob").first(),
  box = await knob.boundingBox();
await page.mouse.move(box.x + 10, box.y + 10);
await page.mouse.down();
await page.mouse.move(box.x + 10, box.y - 32, { steps: 10 });
await page.mouse.up();
assert.ok((await take()).some((v) => v[0] === 103 && v[1] === 176));
await click("nav button:nth-child(6)");
await click("#factory");
await wait(200);
await cmd([10, 1, 56], [35, 0, 8], [35, 4, 16], [34, 32, 3], [28, 2, 85, 0], [32, 0, 73], [3, 2]);
await wait(180);
assert.equal((await state())[6], 1);
assert.ok(await page.evaluate(() => Crossing.silent()));
const before = (await state())[7];
await wait(290);
assert.notEqual((await state())[7], before);
await click("#sound");
await cmd([12, 1, 60, 101], [12, 1, 64, 100], [12, 1, 67, 103]);
await wait(40);
assert.ok((await state())[5] >= 3);
await click("#sound");
await wait(220);
assert.equal((await state())[6], 1);
assert.equal((await state())[256], 56);
assert.equal(await page.evaluate(() => JSON.parse(Crossing.snapshot())[2]), 0);
await cmd([12, 1, 60, 0], [12, 1, 64, 0], [12, 1, 67, 0], [3, 0]);
await click("nav button:nth-child(5)");
await click("#scan");
await click("#assign");
await page.selectOption("#lamp", "out");
await wait(220);
assert.ok(await page.evaluate(() => sent.length >= 55));
await page.evaluate(() => fake.inputs.get("keys").onmidimessage({ data: [144, 68, 101] }));
await page.evaluate(() => {
  const p = fake.inputs.get("keys");
  fake.inputs.clear();
  fake.onstatechange();
  if (p.onmidimessage) throw Error("stale");
  fake.inputs.set("keys", p);
  fake.onstatechange();
});
await click("#assign");
await cmd([1], [2]);
console.log(
  "Chord, backing, mute continuity, macro dial, labels, copy and paste controls, MIDI detach and reconnect, 55 feedback packets",
);
await click("nav button:nth-child(6)");
await cmd([34, 2304, 5]);
await click("#save");
await wait(180);
await click("#boot");
await wait(180);
const [download] = await Promise.all([page.waitForEvent("download"), click("#export")]);
await download.saveAs("build/r181/base/android/out/host/AAEEA.mmp");
require("child_process").execFileSync("bash", ["r181/exchange.sh"], { stdio: "inherit" });
await page.reload();
await ready();
let s = await state();
assert.deepEqual([s[344], s[345], s[346], s[350], s[256], s[6], s[322]], [5, 2304, 8, 16, 56, 0, 85]);
assert.equal(await page.evaluate(() => Crossing.drumLevel(0)), 73);
const load = async (file) => {
  const [f] = await Promise.all([page.waitForEvent("filechooser"), click("#open")]);
  await f.setFiles(file);
  await wait(300);
};
await load("build/r181/base/android/out/host/Android.mmp");
assert.equal((await state())[256], 57);
await load("r181/extra.js");
assert.equal((await state())[256], 57);
await click("#bootOpen");
await wait(200);
assert.equal((await state())[256], 56);
console.log(
  "Studio AAEEA with Violin → Android JNI Viola → Studio. Last song, trim, rejected corrupt file and independent boot OK",
);
await click("nav button:nth-child(5)");
await click("#x-board-box summary");
const fs = require("fs");
const ref = fs.readFileSync(process.argv[3] + "/pack/Crossing.mmp");
const fakeBoard = fs
  .readFileSync("r168/boards-test.js", "utf8")
  .replace(
    'JSON.parse(document.getElementById("x1-assets").textContent).project',
    JSON.stringify(ref.toString("base64")),
  );
for (const kind of [165, 166]) {
  await page.evaluate("(" + fakeBoard.trim().slice(0, -1) + ")(" + kind + ")");
  await click("#x-board");
  await wait(100);
  console.log(await page.innerText("#x-board-log"));
  await click("#x-board-status");
  const [dl] = await Promise.all([page.waitForEvent("download"), click("#x-board-read")]);
  assert.ok(fs.readFileSync(await dl.path()).equals(ref));
  await click("#x-board");
  console.log("Simulated R" + kind + " Web Serial download verified in fresh 1.5 WASM");
}
await click("nav button:nth-child(6)");
await load("build/r181/Missing.mmp");
console.log("Missing project", await page.innerText("#notice"));
assert.ok((await page.innerText("#notice")).includes("Dusk.wav"));
assert.equal((await state())[256], 56);
await click("#factory");
await wait(200);
await cmd([3, 1]);
for (const i of [3, 4, 7, 8, 31, 0, 23, 2]) {
  const pos = await page.evaluate((i) => {
    Crossing.act(6, i);
    return JSON.parse(Crossing.snapshot())[0].slice(7, 9);
  }, i);
  assert.deepEqual(pos, [i, i & ~3]);
}
await cmd([3, 0], [7, 1], [12, 1, 62, 107]);
await wait(300);
await cmd([12, 1, 62, 0]);
for (let i = 0; i < 30 && (await state())[16]; i++) await wait(100);
const take1 = (await state())[14];
assert.ok(take1);
await cmd([10, 1, -2], [5, 0], [5, 1], [8]);
for (let i = 0; i < 40 && (await state())[14] === take1; i++) await wait(100);
assert.notEqual((await state())[14], take1);
await cmd([5, 0], [9]);
assert.equal((await state())[14], take1);
console.log("Applied windows 4/5/8/9/32/1/24/3; record, unload, loop, dub and undo passed");
