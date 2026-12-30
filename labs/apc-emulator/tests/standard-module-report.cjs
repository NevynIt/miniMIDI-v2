// Replay the current module report against the ordinary APC static server.
const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const site = new URL(process.env.APC_URL || 'http://127.0.0.1:8103/');
const report = new URL('standard/inventory.html', site);
const asset = (name) => new URL('report/' + name, report);

async function check(p, width) {
  const errors = [];
  p.setDefaultTimeout(7500);
  p.on('pageerror', (e) => errors.push(e.message));
  const visible = async (selector) => p.waitForSelector(selector, { state: 'visible' });
  const section = async (name) => {
    await p.click('nav a[href="#' + name + '"]');
    await visible('nav a[aria-current][href="#' + name + '"]');
    await layout();
  };
  const layout = async () => {
    assert.equal(await p.evaluate(() => document.documentElement.scrollWidth > innerWidth), false, p.url());
  };
  const download = async (selector) => {
    const [file] = await Promise.all([p.waitForEvent('download'), p.click(selector)]);
    return fs.readFile(await file.path());
  };
  for (const path of ['standard/native/', 'standard/planner.html', '']) {
    await p.goto(new URL(path, site).href);
    const link = p.getByRole('link', { name: 'Module report', exact: true });
    await link.waitFor({ state: 'visible' });
    assert.equal(await link.evaluate((a) => a.href), report.href);
    await layout();
    if (path) {
      const [tab] = await Promise.all([p.waitForEvent('popup'), link.click()]);
      await tab.waitForSelector('.categories');
      assert.equal(tab.url(), report.href);
      await tab.close();
    } else await link.click();
  }
  await visible('.categories');
  assert.equal(p.url(), report.href);
  await layout();
  assert.equal(await p.locator('.categories a').count(), 13);
  assert.deepEqual(await p.locator('.scopes .chip').allTextContents(), [
    '64 · Program',
    '34 · Kernel',
    '14 · Adapter',
    '8 · Pass-through',
  ]);
  for (const name of ['miniMIDI-120.csv','miniMIDI-120.xlsx','boards.csv','linked.csv']) {
    const file = await download('a[download][href="report/' + name + '"]');
    if(['boards.csv','linked.csv'].includes(name)) assert.equal(file.toString().trim().split('\n').length,241);
    assert.deepEqual(file, await fs.readFile(__dirname + '/../web/standard/report/' + name));
  }
  await p.click('.categories a:has-text("Displays & lights")');
  await visible('.module');
  assert.equal(await p.locator('.module').count(), 5);
  await p.click('#clear');
  await p.waitForFunction(() => document.querySelectorAll('.module').length === 120);
  await p.selectOption('#scope', 'Adapter');
  assert.equal(await p.locator('.module').count(), 14);
  await section('overview');
  await p.fill('.find input', 'sound.piano');
  await p.press('.find input', 'Enter');
  await visible('.module');
  await p.selectOption('#view', 'est');
  await p.reload();
  await visible('.module');
  assert.equal(await p.inputValue('#view'), 'est');
  assert.equal(await p.locator('.module').count(), 1);
  assert.match(await p.innerText('.module summary'), /µs/);
  await p.click('.module summary');
  await p.click('.body details summary');
  await layout();
  const project = JSON.parse(await download('[data-save]'));
  assert.equal(project.moduleId, 'sound.piano');
  assert.ok(project.files['tables.hpp']);
  assert.equal(project.files['module.cpp'], String(await download('[data-code]')));
  assert.equal(project.files['module.cpp'], await p.textContent('.body pre'));
  await p.click('.body a[href*="?module="]');
  await p.waitForFunction(() => document.querySelector('#project')?.textContent.trim() === 'Piano');
  await p.setInputFiles('#import', {
    name: 'piano.json',
    mimeType: 'application/json',
    buffer: Buffer.from(JSON.stringify(project)),
  });
  await visible('#tabs button:has-text("tables.hpp")');
  await p.goto(report.href + '#pico');
  await visible('[data-example]');
  for(const name of ['Tracks scene','Rhythm scene','Tracks patch','Split keys'])assert((await p.innerText('#page')).includes(name));
  assert.match(await p.innerText('#page'), /WeAct RP2350B/);
  assert.match(await p.innerText('#page'), /YD-RP2040/);
  const example = JSON.parse(await download('[data-example]'));
  assert.ok(example.files['tables.hpp']);
  await layout();
  await section('samples');
  assert.match(await p.innerText('.gallery'), /243 of 245/);
  assert.match(await p.innerText('.gallery'), /445 scenes/);
  await section('firmware');
  assert.equal(await p.locator('#refs .card').count(), 90);
  await p.fill('#lookup', 'M56');
  assert.equal(await p.locator('#refs .card').count(), 1);
  await section('catalogue');
  await p.locator('.module').evaluateAll((all) => all.forEach((el) => (el.open = true)));
  await p.waitForFunction(() => document.querySelectorAll('.module .body').length === 120);
  await layout();
  await p.click('#back');
  const brand = p.getByRole('link', { name: 'miniMIDI Labs', exact: true });
  assert.equal(await brand.getAttribute('href'), '/minimidi');
  // The host proxy, outside the APC service, owns the Labs index.
  await p.route('**/minimidi', (route) => route.fulfill({ body: 'Labs' }));
  if (width < 400) await brand.locator('svg').tap();
  else await brand.press('Enter');
  await p.waitForURL(new URL('/minimidi', site).href);
  assert.deepEqual(errors, []);
  console.log(width, 'px links, filters, source, editor import, downloads and Labs return OK');
}
(async () => {
  const snapshot = await (await fetch(asset('catalogue.json'))).json();
  const sizes = await (await fetch(new URL('native/group-sizes.json', report))).json();
  assert.equal(new Set(snapshot.items.map((t) => t.id)).size, 120);
  for (const t of snapshot.items) {
    assert.ok(snapshot.files[t.id], t.id);
    for (const chip of ['rp2040', 'rp2350']) assert.equal(t.groupBuild[chip].mmg, sizes[t.id][chip], t.id);
  }
  const browser = await chromium.launch({ args: ['--no-sandbox'] });
  try {
    for (const width of [320, 390, 1280]) {
      const p = await browser.newPage({
        viewport: { width, height: 844 },
        isMobile: width < 500,
        hasTouch: width < 500,
      });
      await check(p, width);
      await p.close();
    }
  } finally {
    await browser.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
