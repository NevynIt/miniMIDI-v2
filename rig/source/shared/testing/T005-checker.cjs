// O001/T005 offline transport-evidence checker. Node >= 18, no dependencies.
// Wire oracle: firmware/contracts/slice1_smoke.tsv and slice1.md (T006 v1).
// Example captures and build/USB identities are synthetic only.
const roles = ["midi-tx", "midi-rx", "cdc"];
const candidateFields = ["build", "uf2Sha256"];
const profileFields = ["path", "vid", "pid", "serial", "product", "bcdDevice", "config"];
const snapshotFields = [...profileFields, "bus", "address"];
const receipts = ["buildLoad", "descriptors", "bindings", "rawIO", "lifecycle"];
const check = (v, msg) => { if (!v) throw new Error(msg); };
const has = (v, k) => Object.prototype.hasOwnProperty.call(v, k);
const shape = (v, keys, at) => {
  check(v && typeof v === "object" && !Array.isArray(v), at + ": expected object");
  for (const k of keys) check(has(v, k), at + ": missing " + k);
  for (const k of Object.keys(v)) check(keys.includes(k), at + ": unexpected " + k);
};
const eq = (actual, expected, at) =>
  check(actual === expected, at + ": expected " + JSON.stringify(expected) +
    ", observed " + JSON.stringify(actual));
const fields = (actual, expected, keys, at) => {
  for (const k of keys) eq(actual[k], expected[k], at + "." + k);
};
const int = (v, lo, hi, at) =>
  check(Number.isSafeInteger(v) && v >= lo && v <= hi, at + ": out of range");
const str = (v, at) => check(typeof v === "string" && v.trim().length > 0, at + ": expected nonempty string");
const format = (v, re, at) => check(typeof v === "string" && re.test(v), at + ": invalid format");
const hex = (v, at) => format(v, /^(?:[0-9a-f]{2})+$/, at);
const bhex = n => n.toString(16).padStart(2, "0");
const ascii = s => Array.from(s, c => bhex(c.charCodeAt(0))).join("");
const asciiFromHex = h => (h.match(/../g) || []).map(b => String.fromCharCode(parseInt(b,16))).join("");
const u32 = n => n.toString(16).toUpperCase().padStart(8,"0");
const clone = a => JSON.parse(JSON.stringify(a));

function expectedRows(plan) {
  shape(plan, ["candidate", "profile", "maxGapUs", "quietUs", "nonces"], "plan");
  shape(plan.candidate, candidateFields, "plan.candidate");
  str(plan.candidate.build, "plan.candidate.build");
  format(plan.candidate.uf2Sha256, /^[0-9a-f]{64}$/, "plan.candidate.uf2Sha256");
  shape(plan.profile, profileFields, "plan.profile");
  for (const k of ["path", "serial", "product"]) str(plan.profile[k], "plan.profile." + k);
  for (const k of ["vid", "pid", "bcdDevice"]) format(plan.profile[k], /^[0-9a-f]{4}$/, "plan.profile." + k);
  int(plan.profile.config, 1, 255, "plan.profile.config");
  int(plan.maxGapUs, 1, Number.MAX_SAFE_INTEGER, "plan.maxGapUs");
  int(plan.quietUs, 1, Number.MAX_SAFE_INTEGER, "plan.quietUs");
  check(Array.isArray(plan.nonces) && plan.nonces.length === 5, "plan: need five nonces");
  for (let i=0; i<5; i++)
    format(plan.nonces[i], /^[0-9A-F]{8}$/, "plan.nonces[" + i + "]");
  check(new Set(plan.nonces).size === 5, "plan: repeated nonce");

  const cdc = (n, label) => {
    const h = plan.nonces[n], count = u32(n);
    return [
      ["cdc-tx", ascii("Q " + h + "\n"), label],
      ["cdc-rx", g => ascii("S " + h + " " + g + " 00000001 00000001 1 " +
        count + " " + count + " 00000000\n"), label]
    ];
  };
  return [
    ...cdc(0, "pre-traffic"),
    ["midi-tx", "903c51", "A On"], ["midi-rx", "904851", "A On"], ...cdc(1,"A held"),
    ["midi-tx", "803c29", "A Off"], ["midi-rx", "804829", "A Off"], ...cdc(2,"A released"),
    ["midi-tx", "924037", "B On"], ["midi-rx", "924c37", "B On"], ...cdc(3,"B held"),
    ["midi-tx", "824013", "B Off"], ["midi-rx", "824c13", "B Off"], ...cdc(4,"B released")
  ];
}

function verify(plan, evidence) {
  const expected = expectedRows(plan);
  shape(evidence, ["candidate", "before", "after", "refs", "capture", "events"], "evidence");
  shape(evidence.candidate, candidateFields, "evidence.candidate");
  fields(evidence.candidate, plan.candidate, candidateFields, "evidence.candidate");
  shape(evidence.refs, receipts, "refs");
  for (const k of receipts) str(evidence.refs[k], "refs." + k);
  for (const when of ["before", "after"]) {
    const s = evidence[when];
    shape(s, ["usb", "streams"], when);
    shape(s.usb, snapshotFields, when + ".usb");
    fields(s.usb, plan.profile, profileFields, when + ".usb");
    for (const k of ["bus", "address"]) int(s.usb[k], 1, 255, when + ".usb." + k);
    shape(s.streams, roles, when + ".streams");
    for (const r of roles) {
      const at = when + ".streams." + r, stream = s.streams[r];
      shape(stream, ["node", "parent"], at);
      str(stream.node, at + ".node");
      shape(stream.parent, snapshotFields, at + ".parent");
      fields(stream.parent, s.usb, snapshotFields, at + ".parent");
      if (when === "after") eq(stream.node, evidence.before.streams[r].node, at + ".node");
    }
    for (const r of ["midi-tx", "midi-rx"])
      check(s.streams[r].node !== s.streams.cdc.node, when + ": CDC and MIDI are not separate endpoints");
  }
  fields(evidence.after.usb, evidence.before.usb, snapshotFields, "same configuration");
  const cap = evidence.capture;
  shape(cap, ["startUs", "endUs", "usbEvents", "errors", "residual"], "capture");
  int(cap.startUs, 0, Number.MAX_SAFE_INTEGER, "capture.startUs");
  int(cap.endUs, cap.startUs + 1, Number.MAX_SAFE_INTEGER, "capture.endUs");
  for (const k of ["usbEvents", "errors", "residual"]) {
    check(Array.isArray(cap[k]), "capture." + k + ": expected array");
    check(cap[k].length === 0, "capture." + k + ": unexpected " + JSON.stringify(cap[k][0]));
  }
  check(Array.isArray(evidence.events), "events: expected array");
  eq(evidence.events.length, expected.length, "record count");
  let prev = cap.startUs, generation;
  evidence.events.forEach((v, i) => {
    const [kind, want, label] = expected[i];
    const at = "record " + (i+1) + " (" + label + ", " + kind + ")";
    shape(v, ["us", "kind", "hex", "transferred"], at);
    int(v.us, prev, cap.endUs, at + ".us");
    if (i > 0) check(v.us - prev <= plan.maxGapUs, at + ": exceeded max inter-record gap");
    prev = v.us;
    eq(v.kind, kind, at + ".kind");
    hex(v.hex, at + ".hex");
    // Only G is unknown beforehand. Read it once from the pre-traffic frame,
    // require canonical, nonzero hex, and compare it byte-for-byte thereafter.
    if (kind === "cdc-rx" && generation === undefined) {
      generation = asciiFromHex(v.hex.slice(22,38));
      format(generation, /^[0-9A-F]{8}$/, at + ".generation");
      check(generation !== "00000000", at + ": zero generation");
    }
    const bytes = typeof want === "function" ? want(generation) : want;
    if (v.hex !== bytes) {
      let p = 0;
      while (p < Math.min(bytes.length, v.hex.length) &&
             bytes.slice(p,p+2) === v.hex.slice(p,p+2)) p += 2;
      const show = h => p < h.length ? "0x" + h.slice(p,p+2) : "end of record";
      throw new Error(at + ": byte " + p/2 + " expected " + show(bytes) +
        ", observed " + show(v.hex) + " (expected " + bytes.length/2 +
        " bytes, observed " + v.hex.length/2 + ")");
    }
    eq(v.transferred, bytes.length/2, at + ".transferred");
  });
  check(evidence.events[0].us - cap.startUs >= plan.quietUs, "missing pre-traffic quiet window");
  check(cap.endUs - prev >= plan.quietUs, "missing post-traffic quiet window");
}

function example() {
  const build = "SYNTHETIC-DEMO-BUILD";
  const nonces = ["A1B2C3D4","BE4132AC","BA5288E0","69CD4A20","0E16FC5B"];
  const plan = {
    candidate:{build, uf2Sha256:"ab".repeat(32)},
    profile:{path:"3-1", vid:"cafe", pid:"d00d", serial:"SYNTHETIC-YD", product:build, bcdDevice:"0101", config:1},
    maxGapUs:500000, quietUs:200000, nonces
  };
  const usb = {...plan.profile, bus:3, address:57};
  const stream = node => ({node, parent:{...usb}});
  const snap = {usb, streams:{"midi-tx":stream("/synthetic/midi"),
    "midi-rx":stream("/synthetic/midi"), cdc:stream("/synthetic/acm")}};
  // Literal synthetic capture, including a stable G != 1. No expectedRows calls.
  const rec = [
    ["cdc-tx",ascii("Q A1B2C3D4\n")],
    ["cdc-rx",ascii("S A1B2C3D4 0000017A 00000001 00000001 1 00000000 00000000 00000000\n")],
    ["midi-tx","903c51"], ["midi-rx","904851"],
    ["cdc-tx",ascii("Q BE4132AC\n")],
    ["cdc-rx",ascii("S BE4132AC 0000017A 00000001 00000001 1 00000001 00000001 00000000\n")],
    ["midi-tx","803c29"], ["midi-rx","804829"],
    ["cdc-tx",ascii("Q BA5288E0\n")],
    ["cdc-rx",ascii("S BA5288E0 0000017A 00000001 00000001 1 00000002 00000002 00000000\n")],
    ["midi-tx","924037"], ["midi-rx","924c37"],
    ["cdc-tx",ascii("Q 69CD4A20\n")],
    ["cdc-rx",ascii("S 69CD4A20 0000017A 00000001 00000001 1 00000003 00000003 00000000\n")],
    ["midi-tx","824013"], ["midi-rx","824c13"],
    ["cdc-tx",ascii("Q 0E16FC5B\n")],
    ["cdc-rx",ascii("S 0E16FC5B 0000017A 00000001 00000001 1 00000004 00000004 00000000\n")]
  ];
  const evidence = {
    candidate:clone(plan.candidate), before:clone(snap), after:clone(snap),
    refs:Object.fromEntries(receipts.map(k => [k,"synthetic-only/" + k])),
    capture:{startUs:0,endUs:1000000,usbEvents:[],errors:[],residual:[]},
    events:rec.map(([kind,hex],i) => ({us:250000+25000*i,kind,hex,transferred:hex.length/2}))
  };
  return {plan,evidence};
}

function selfTest(report) {
  const {plan,evidence} = example();
  verify(plan,evidence);
  report("MATCH synthetic baseline: 2 distinct On/Off pairs + 5 complete tagged CDC exchanges with stable G=0x17A");
  let rejected = 0;
  const expectReject = (name, mutate, reason) => {
    const p = clone(plan), e = clone(evidence);
    mutate(e,p);
    try { verify(p,e); }
    catch (err) {
      check(err.message.includes(reason), name + " rejected for wrong reason: " + err.message);
      rejected++;
      report("REJECT " + name + " — " + err.message);
      return;
    }
    throw new Error("unexpected match: " + name);
  };
  const setBytes = (r, hex) => {r.hex = hex; r.transferred = hex.length/2;};
  const editText = (r, old, updated) => setBytes(r, ascii(asciiFromHex(r.hex).replace(old,updated)));
  expectReject("CDC on other parent", e => {e.before.streams.cdc.parent.path="3-2";}, "before.streams.cdc.parent.path");
  expectReject("MIDI IN on other parent", e => {e.before.streams["midi-rx"].parent.path="3-2";}, "before.streams.midi-rx.parent.path");
  expectReject("wrong loaded build", e => {e.candidate.build="older";}, "evidence.candidate.build");
  expectReject("wrong UF2 hash", e => {e.candidate.uf2Sha256="cd".repeat(32);}, "evidence.candidate.uf2Sha256");
  expectReject("wrong live USB product", e => {e.before.usb.product="incumbent";}, "before.usb.product");
  expectReject("wrong bcdDevice despite matching product", e => {e.before.usb.bcdDevice="0100";}, "before.usb.bcdDevice");
  expectReject("changed configuration", e => {e.after.usb.config=2;}, "after.usb.config");
  expectReject("parent readdressed", e => {
    e.after.usb.address++;
    for (const r of roles) e.after.streams[r].parent.address++;
  }, "same configuration.address");
  expectReject("lifecycle event despite matching snapshots", e => {e.capture.usbEvents.push("remove 3-1");}, "capture.usbEvents");
  expectReject("wrong transformed key", e => {setBytes(e.events[3],"904751");}, "record 4");
  expectReject("channel 3 collapsed to channel 1", e => {setBytes(e.events[11],"904c37");}, "record 12");
  expectReject("altered Note Off velocity", e => {setBytes(e.events[15],"824c00");}, "record 16");
  expectReject("wrong nonce in sent request", e => {editText(e.events[4],"BE4132AC","BA5288E0");}, "record 5");
  expectReject("crossed CDC replies", e => {
    const a=e.events[5].hex, b=e.events[13].hex; setBytes(e.events[5],b); setBytes(e.events[13],a);
  }, "record 6");
  expectReject("stale A reply in B with B counters", e => {
    editText(e.events[13],"69CD4A20","BE4132AC");
  }, "record 14");
  expectReject("repeated planned nonce", (e,p) => {p.nonces[4]=p.nonces[0];}, "plan: repeated nonce");
  expectReject("zero generation at baseline", e => {editText(e.events[1],"0000017A","00000000");}, "zero generation");
  expectReject("generation changed although USB snapshots match", e => {
    editText(e.events[17],"0000017A","0000017B");
  }, "record 18");
  expectReject("nonzero baseline RX", e => {
    editText(e.events[1],"1 00000000","1 00000001");
  }, "record 2");
  expectReject("wrong held-state readback", e => {
    editText(e.events[13]," 1 "," 0 ");
  }, "record 14");
  expectReject("wrong revision with enabled route", e => {
    editText(e.events[13],"00000001 00000001 1","00000001 00000002 1");
  }, "record 14");
  expectReject("last Off not counted as accepted TX", e => {
    editText(e.events[17],"00000004 00000004","00000004 00000003");
  }, "record 18");
  expectReject("MIDI refusal on final readback", e => {
    editText(e.events[17],"00000000\n","00000001\n");
  }, "record 18");
  expectReject("truncated CDC reply", e => {setBytes(e.events[5],e.events[5].hex.slice(0,-2));}, "record 6");
  expectReject("CRLF CDC reply", e => {editText(e.events[5],"\n","\r\n");}, "record 6");
  expectReject("lowercase hex reply", e => {editText(e.events[5],"BE4132AC","be4132ac");}, "record 6");
  expectReject("CDC trailing byte", e => {setBytes(e.events[5],e.events[5].hex+"0a");}, "record 6");
  expectReject("extra record", e => {e.events.push(e.events[17]);}, "record count");
  expectReject("missing record", e => {e.events.splice(7,1);}, "record count");
  expectReject("unconsumed trailing input", e => {e.capture.residual.push("midi-rx: fe");}, "capture.residual");
  expectReject("short host write", e => {e.events[2].transferred=2;}, "record 3");
  expectReject("CDC reply outside note window", e => {
    const [reply,off] = e.events.slice(5,7);
    e.events[5]={...off,us:reply.us}; e.events[6]={...reply,us:off.us};
  }, "record 6");
  expectReject("missing post-drain interval", e => {e.capture.endUs=e.events[17].us;}, "post-traffic quiet");
  report("Self-test complete: 1 synthetic match, " + rejected + " intended rejections. No hardware I/O.");
}

function run(args, read, say) {
  const [cmd, first, second] = args;
  if (args.length === 1 && cmd === "self-test") { selfTest(say); return 0; }
  if (args.length === 1 && (cmd === "example-plan" || cmd === "example-evidence")) {
    say(JSON.stringify(example()[cmd === "example-plan" ? "plan" : "evidence"],null,2)); return 0;
  }
  if (args.length === 3 && cmd === "verify") {
    verify(JSON.parse(read(first)),JSON.parse(read(second)));
    say("TRANSCRIPT MATCH only; verify live acquisition, identity and load receipts independently.");
    return 0;
  }
  throw new Error("usage: node T005-checker.cjs self-test | example-plan | example-evidence | verify PLAN.json EVIDENCE.json");
}

if (typeof require === "function" && typeof module === "object" && require.main === module) {
  try {
    const fs = require("node:fs");
    process.exitCode = run(process.argv.slice(2), path => fs.readFileSync(path,"utf8"), console.log);
  } catch (e) {
    console.error("NOT PROVEN — " + e.message);
    process.exitCode = 1;
  }
}
