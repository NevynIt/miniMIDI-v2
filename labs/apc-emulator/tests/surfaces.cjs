// End to end from APC port bytes through the real compiled modules back to LEDs.
const assert = require("node:assert/strict");
const stock = require("../web/surfaces/stock.js");
for (const name of ["session", "controller", "pages", "midi"]) require("../web/surfaces/" + name + ".js");
const ports = { keybed: "keys-A", panel: "pads-A", feedback: "lamps-A" };
const on = (n, v = 127) => [144, n, v], off = n => [128, n, 0];
const eq = assert.deepEqual;
async function setup() {
  const s = await createSurfaceSession(stock);
  let now = 0;
  const messages = [], actions = [], leds = {};
  const pages = [...ApcPages.defaults];
  pages[1] = [ApcPages.steps, ApcPages.lanes];
  const surface = ApcSurface.create({ ...s, pages, ports,
    now: () => now,
    dispatch(a) { actions.push(a); return s.dispatch(a); },
    feedback(id, b) { eq(id, ports.feedback); messages.push(b); leds[b[1]] = b; }
  });
  const put = b => surface.input(ports.panel, b);
  const key = b => surface.input(ports.keybed, b, 300.25);
  const tap = n => { put(on(n)); put(off(n)); };
  function tick(n = 1) {
    for (let i = 0; i < n; ++i) s.render(32);
    now += n * 2048 / 48;
    surface.refresh();
    return s.read();
  }
  return { ...s, surface, put, tap, key, tick, messages, actions, leds };
}

async function test() {
  const a = await setup(), b = await setup();
  const { surface: c, put, key, tap, tick, leds, read } = a;
  eq(a.messages.length, 55);
  c.refresh();
  eq(a.messages.length, 55);
  c.refresh(true);
  eq(a.messages.slice(55), a.messages.slice(0,55));
  eq(a.actions, []);
  eq(leds[33], [0x96,33,28]);
  assert(!c.input("unrelated", on(35)));
  for (const bad of [[], [127,1,1], [144,1,128], [176,4,-1], [144,4,0.5], null]) assert(!put(bad));
  put(on(35));
  put(on(35));
  eq(a.actions.length, 1);
  eq(read().routes[0][3], 4);
  eq(leds[35], [0x92,35,12]);
  put(on(35,0));
  eq(tick().routes[0][3], 1);
  eq(leds[35], [0x96,35,28]);
  eq(b.read().routes[0][3], 0);
  eq(b.actions, []);
  key(on(64,91));
  tap(83);
  key(off(64));
  eq(a.actions.slice(-2).map(x => x.bytes), [on(64,91), off(64)]);
  assert(a.actions.slice(-2).every(a => a.portId === ports.keybed && a.time === 300.25));
  eq(tick().delivered.slice(0,6), [0,2,0,2,0,2]);
  tap(82);
  tap(39);
  eq(tick().routes[0][7], 3);
  eq(leds[39], [0x9a,39,8]);
  tap(66);
  eq(tick().routes[0][7], 1);
  tap(65);
  tap(6);
  eq(tick().routes[9][6], 2);
  eq(leds[6], [0x9f,6,32]);
  tap(6);
  tap(64);
  tap(37);
  tick();
  tap(93); // invalid overdub with recorder disconnected
  assert(c.view().rejected && !read().playing);
  tap(37);
  tick();

  tap(83);
  tap(39); // lead
  put(on(24));
  const before = a.actions.length;
  key(on(72,79));
  eq(read().tracks[7].steps[0].pitch,72);
  eq(read().tracks[7].steps[0].velocity,79);
  tap(85);
  key(off(72));
  put(off(24));
  eq(a.actions.length, before+1); // no leak, no tap-erase
  tap(83);
  put(on(25)); // abort a half-gesture at a page boundary
  tap(82);
  put(off(25));
  eq(read().tracks[7].steps[1],null);
  tap(83);
  put(on(98));
  tap(24);
  put(off(98));
  put([176,49,127]);
  eq(read().tracks[7].steps[0].velocity,78);
  put([176,50,2]);
  put([176,51,127]);
  put([176,52,5]);
  put([176,53,127]);
  const mainLevel=read().strips[7].level;
  put([176,55,2]);
  eq(read().strips[7].level,mainLevel+2);
  put([176,55,126]);
  put(on(98)); put([176,55,2]); put(off(98));
  const lane = read().tracks[7];
  eq([lane.steps[0].gate,lane.steps[0].chance,lane.swing,lane.transpose,read().bpm],[95,99,5,-1,114]);
  tap(91);
  tick(5);
  put(on(98)); tap(83); put(off(98));
  eq(c.view().titles[1],"Lanes");
  assert(read().playing && read().step > 0);
  tap(1); // lanes tracks 5–8
  eq(c.view().pads[24].mode,0x96);
  tap(9); // lead step 2
  c.select(1,true);
  eq(c.view().titles[1],"Steps");
  eq(read().tracks[7].steps[1].pitch,69);
  tap(25);
  eq(read().tracks[7].steps[1],null);
  tap(93);
  eq(read().recorder,7);
  key(on(61,70));
  tick();
  key(off(61));
  tick();
  tap(93);
  eq(read().tracks[7].slots[0],2);
  put(on(98)); tap(93); put(off(98));
  eq(read().tracks[7].slots[0],1);
  tap(84);
  tap(65);
  eq(read().tracks[0].pending,1);
  eq(leds[24],[0x9f,24,8]);
  assert(tick(52).tracks.every(t => t.slot === 1 && t.pending < 0));
  tap(0);
  assert(read().tracks[0].mute);
  tap(81);
  put(on(98)); tap(32); put(off(98));
  eq(read().tracks[0].slot,4);

  tap(85);
  tap(20); // kit, 50%
  put([176,52,1]);
  eq(read().strips[4].level,51);
  put(on(98)); put([176,52,123]); put(off(98));
  eq(read().strips[4].pan,59);
  tap(68);
  eq(read().strips[4].pan,64);
  tap(4);
  assert(read().strips[4].mute);
  tap(86);
  tap(20);
  eq(read().strips[4].routes,7);
  const size = a.actions.length;
  tap(21); tap(22); tap(14); tap(31); // no return loops or master sends
  eq(a.actions.length,size);
  put(on(98)); tap(81); put(off(98));
  assert(read().panic && !read().playing);
  tap(91);
  assert(read().panic && c.view().rejected);
  put(on(98)); tap(91); put(off(98));
  assert(!read().panic && !read().playing);
  eq(tick().dropped,0);
  // A new one-pad page depends only on the supplied host.
  c.replace(4, () => ({ title: "Test", draw: ctx => ({
    pads: [{ color: 13, press: () => ctx.send({ type: "tempo", bpm: 130 }) }]
  }) }));
  tap(32);
  eq(read().bpm,130);
  eq(b.read().bpm,112);
  // The mk2 sends larger relative increments on quicker turns. The same
  // encoder always reaches Main across a scene or editor change.
  const startLevel = b.read().strips[7].level;
  for (const [scene, name] of [[82,"Patchbay"], [83,"Steps"], [83,"Lanes"],
    [84,"Patterns"], [85,"Mixer"], [86,"Sends"]]) {
    if (name === "Lanes") b.put(on(98));
    b.tap(scene);
    if (name === "Lanes") b.put(off(98));
    const view = b.surface.view();
    eq(view.titles[view.index], name);
    const bpm = b.read().bpm;
    b.put([176,55,3]);
    eq(b.read().strips[7].level, startLevel + 3);
    b.put([176,55,125]);
    eq([b.read().bpm, b.read().strips[7].level], [bpm, startLevel]);
    if (scene === 83) {
      b.put(on(98)); b.put([176,55,2]); b.put(off(98));
      eq([b.read().bpm, b.read().strips[7].level], [bpm + 2, startLevel]);
    }
  }
  key(on(60)); key([176,64,127]);
  c.dispose();
  eq(a.actions.slice(-2).map(m => m.bytes),[off(60), [176,64,0]]);
  assert(Object.values(leds).every(m => m[2] === 0));
  assert(!key(on(62)));
  b.surface.dispose();
  console.log("WASM + APC OK. Six layouts, two independent sessions, physical port IDs, readback and ownership.");
}
test().catch(error => { console.error(error); process.exitCode = 1; });
