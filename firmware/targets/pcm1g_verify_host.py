"""Check actual PCM1G1 host-fake exports against frozen T069 and T034.

No Device private fields, USB access, acquisition/claim or native scoring.
"""
from hashlib import sha256
import json
from pathlib import Path
import runpy
import struct
import subprocess
import sys

K = 0x1234
G_TAGS = (0x5678, 0x5679)
P_TAGS = (1, 2, 3, 4, 5)
GATE_ORDER = ("j0", "g0", "g1", "j1")
STOP_ORDER = ("j2", "j3", "j4")
SIZES = dict(j0=256, g0=128, g1=128, j1=256, j2=256, j3=256, j4=256)


def require(ok, label):
    if not ok:
        raise ValueError(f"T069 host oracle: {label}")


def zero(s, keys, label):
    require(not any(s[k] for k in keys), label)


def matching(a, b, keys, label):
    require(all(a[k] == b[k] for k in keys), label)


def wide(s, prefix):
    return s[prefix + "Lo"] | s[prefix + "Hi"] << 32


def decode(raw, keys, magic, tag, tag_key):
    require(len(keys) == len(set(keys)) and len(raw) == 4 * len(keys), "receipt size/layout")
    s = dict(zip(keys, struct.unpack(f"<{len(keys)}I", raw)))
    require(raw[:4] == magic and s[tag_key] == tag, "raw receipt magic/tag")
    return s


def bank(s, prefix, epoch, packet):
    vals = ["epoch", "p", "bank", "len", "epFlags", "bufStatus"]
    require(tuple(s[f"{prefix}.{f}"] for f in vals) == (epoch, packet, 0, 96, 1, 0),
            f"{prefix}: expected one bank0, e{epoch}/p{packet} owned")
    require(s[f"{prefix}.ticket"] != 0 and
            s[f"{prefix}.bankCtrl16"] & 0x87ff == 0x8460,
            f"{prefix}: matching ticket/AVAIL/FULL/length")


def counts(s, arms, complete, expected_alt, epoch, label):
    got = tuple(s[k] for k in ("asAlt", "lastEpoch", "nArm", "preloadCount",
                              "nHwComplete", "nSwConsumed"))
    require(got == (expected_alt, epoch, arms, arms, complete, complete), label)
    zero(s, ("nQueuedRefs", "nProvenCancel", "cancelAckTicket", "nAmbiguous",
             "lateOldEvents", "faultBits", "reserved0", "reserved1"),
         f"{label}: no unexpected ref/cancel/fault")


def verify_gate(j0, g0, g1, j1, spec, stream):
    for g, j in ((g0, j0), (g1, j1)):
        require(g["effectiveConfig"] == j["effectiveConfig"] == 1 and
                g["p1BusResetSeq"] == j["busResetSeq"] != 0 and
                g["p1MountSeq"] == j["mountSeq"] != 0 and
                g["observerResetEpoch"] != 0 and wide(g, "cookie") != 0,
                "same configured guard/P1 context")
        zero(g, ("firstFailure", "unsafeHistory"), "guard has fault or unsafe history")
    matching(g0, g1, ("cookieLo", "cookieHi", "observerResetEpoch", "p1BusResetSeq",
                      "p1MountSeq", "preGrantDenied", "effectiveConfig"), "guard context changed")
    s0 = g0["currentSetupSeq"]
    require(0 < s0 <= 0xffffffff - 3 and g0["gateState"] == 0 and
            g0["preGrantDenied"] == 128, "G0 not CLOSED after benign fake denials")
    zero(g0, spec["receiptLE32"][spec["receiptLE32"].index("runK"):],
         "G0 contains grant/permit/start history")
    counts(j0, 0, 0, 0, 0, "P1 J0 not pristine")
    zero(j0, ("lastStopDisposition", "lastStopEpoch", "stopEntry.ticket",
              "fenceOrd", "live.ticket", "activeStartOrd", "firstTicket"),
         "P1 J0 contains previous ownership or stream")

    require(tuple(g1[k] for k in ("currentSetupSeq", "grantSetupSeq", "terminalTicket",
                                 "consumeSetupSeq")) == (s0 + 3, s0 + 1, s0 + 1, s0 + 2),
            "G1 not first setup after grant then actual SET1")
    require(tuple(g1[k] for k in ("gateState", "runK", "grantOrd", "consumeOrd", "matchedFlags"))
            == (3, K, 1, 2, 0x3f), "G1 not matched terminal + distinct one-shot consume")
    zero(g1, ("p1ArmsAtTerminal", "p1ArmsAtConsume"),
         "Audio primed before terminal or before SET1 consumed")
    setup, term, consume = (wide(g1, stem) for stem in ("setupUs", "terminalUs", "consumeUs"))
    require(0 < wide(j0, "uptimeUs") <= wide(g0, "nowUs") <= setup <= term <= consume
            <= wide(g1, "nowUs") <= wide(j1, "uptimeUs"),
            "incoherent or reversed capture/terminal/consume/receipt order")
    budget = spec["absoluteMaxGrantSetupToConsumeUsExclusive"]
    require(term - setup < budget and consume - setup < budget,
            "permit did not spend in the same absolute exclusive budget")

    counts(j1, 1, 0, 1, 1, "P1 J1 not first owned p0")
    bank(j1, "live", 1, 0)
    require(g1["p1StartOrd"] == j1["activeStartOrd"] != 0 and
            g1["p1FirstTicket"] == j1["firstTicket"] == j1["live.ticket"] != 0,
            "guard projection is not this stream's actual first ownership")
    require(0 < j1["activeStartOrd"] < j1["firstArmOrd"] <= j1["eventOrdinal"] and
            (j1["firstEpoch"], j1["firstP"], j1["firstLen"], j1["firstSampleBits"])
            == (1, 0, 96, int.from_bytes(stream[:2], "little")),
            "actual first sample/bank differs from e1/p0")
    zero(j1, ("firstIrqTicket", "firstConsumedTicket", "lastIrqTicket", "lastConsumedTicket",
              "lastStopDisposition", "stopEntry.ticket"), "P1 J1 has completion or old stop")


def verify_stop(j2, j3, j4, want):
    require(j2["effectiveConfig"] == 1 and j2["busResetSeq"] and j2["mountSeq"] and
            wide(j2, "uptimeUs") != 0, "configured stop fixture context")
    for current, following in ((j2, j3), (j3, j4)):
        matching(current, following, ("busResetSeq", "mountSeq", "effectiveConfig",
                  "activeStartOrd", "firstArmOrd", "firstTicket"), "P1 context changed")
        require(wide(current, "uptimeUs") < wide(following, "uptimeUs") and
                current["eventOrdinal"] <= following["eventOrdinal"], "P1 timesteps regressed")
    counts(j2, 65, 64, 1, 1, "P1 J2 p64 counts")
    require((j2["firstEpoch"], j2["firstP"], j2["firstLen"], j2["firstSampleBits"])
            == (1, 0, 96, int.from_bytes(want[:2], "little")) and
            0 < j2["activeStartOrd"] < j2["firstArmOrd"], "stop fixture did not start at e1/p0")
    bank(j2, "live", 1, 64)
    require(j2["firstTicket"] == j2["firstIrqTicket"] == j2["firstConsumedTicket"] != 0 and
            j2["firstArmOrd"] < j2["firstIrqOrd"] < j2["firstConsumedOrd"] <= j2["eventOrdinal"] and
            0 < j2["lastIrqTicket"] == j2["lastConsumedTicket"] < j2["live.ticket"],
            "P1 first/last consumption not correlated")

    for name, s in (("blocked J3", j3), ("denied reopen J4", j4)):
        counts(s, 65, 64, 0, 1, name)
        require(s["lastStopDisposition"] == 4 and s["lastStopEpoch"] == 1,
                f"{name}: fixture expects RETIRE_BLOCKED, never retirement/restart")
        bank(s, "stopEntry", 1, 64)
        require(all(j2[k] == s[k.replace("live.", "stopEntry.")]
                    for k in j2 if k.startswith("live.")),
                f"{name}: original p64 bank/ticket changed")
        require(j2["eventOrdinal"] < s["stopEntryOrd"] < s["fenceOrd"] <= s["eventOrdinal"],
                f"{name}: stop/fence precedes pre-stop witness")
        require(s["stopHwOwnedMask"] == 1 and not s["stopRefsAtEntry"] and
                (s["fenceOwnedMask"] or s["fenceBufStatus"] or s["fenceOldRefs"]),
                f"{name}: no observable unresolved bank")
        zero(s, ("terminalTicket", "terminalIrqTicket", "terminalConsumedTicket"),
             f"{name}: falsely reported old terminal")
    matching(j3, j4, ("stopEntryOrd", "fenceOrd", "fenceOwnedMask", "fenceBufStatus",
                      "fenceOldRefs", "firstConsumedTicket"), "denied reopen changed old evidence")
    require(j4["refusedOpenCount"] == j3["refusedOpenCount"] + 1,
            "no explicit refusal or unexpected extra reopen")


def split_frames(raw, order):
    require(len(raw) == sum(SIZES[n] for n in order), "incomplete/extra fake receipt bytes")
    pos, frames = 0, {}
    for key in order:
        frames[key] = raw[pos:pos + SIZES[key]]
        pos += SIZES[key]
    return frames


def verify(gate_raw, samples_raw, stop_raw, spec, pcm, want):
    # Three declared processes/scenarios: never join contexts across boots.
    gates = split_frames(gate_raw, GATE_ORDER)
    p0, p1 = [decode(gates[f"j{i}"], pcm["snapLE32"], b"P1S1", P_TAGS[i], "challenge16")
              for i in (0, 1)]
    g0, g1 = [decode(gates[f"g{i}"], spec["receiptLE32"], b"G1S1", G_TAGS[i], "echoJ")
              for i in (0, 1)]
    verify_gate(p0, g0, g1, p1, spec, want)
    require(samples_raw == want, "truncated, reordered, wrong-epoch or altered fake PCM")

    stops = split_frames(stop_raw, STOP_ORDER)
    j2, j3, j4 = [decode(stops[f"j{i}"], pcm["snapLE32"], b"P1S1", P_TAGS[i], "challenge16")
                  for i in (2, 3, 4)]
    verify_stop(j2, j3, j4, want)
    return (g0["currentSetupSeq"], g1["terminalTicket"], g1["consumeSetupSeq"],
            j2["live.ticket"])


def exported(tool, *args):
    return subprocess.run([str(tool), *args], capture_output=True, check=True, timeout=10).stdout


def mutate(raw, order, frame, word, keys, value):
    out = bytearray(raw)
    offset = sum(SIZES[n] for n in order[:order.index(frame)]) + 4 * keys.index(word)
    struct.pack_into("<I", out, offset, value)
    return bytes(out)


def replace_time(raw, frame, prefix, fields, value):
    out = mutate(raw, GATE_ORDER, frame, prefix + "Lo", fields, value & 0xffffffff)
    return mutate(out, GATE_ORDER, frame, prefix + "Hi", fields, value >> 32)


def negatives(gate, audio, stop, spec, pcm, want):
    g = spec["receiptLE32"]
    p = pcm["snapLE32"]
    cases = []
    for label, word, value in (("extra/missing setup", "currentSetupSeq", 0),
                                ("unmatched terminal", "matchedFlags", 0x1f),
                                ("wrong grant nonce", "runK", K ^ 1),
                                ("premature arm", "p1ArmsAtConsume", 1),
                                ("wrong first ticket", "p1FirstTicket", 0)):
        cases.append((label, mutate(gate, GATE_ORDER, "g1", word, g, value), audio, stop))
    for label, frame, word, value in (("old stop ticket", "j3", "stopEntry.ticket", 0),
                                      ("restart arm after block", "j4", "nArm", 66),
                                      ("former epoch", "j4", "lastEpoch", 2)):
        cases.append((label, gate, audio, mutate(stop, STOP_ORDER, frame, word, p, value)))
    cases.append(("truncated receipt", gate[:-1], audio, stop))
    cases.append(("shifted packet", gate, audio[96:192] + audio[:96] + audio[192:], stop))
    g1 = decode(split_frames(gate, GATE_ORDER)["g1"], g, b"G1S1", G_TAGS[1], "echoJ")
    expiry = wide(g1, "setupUs") + spec["absoluteMaxGrantSetupToConsumeUsExclusive"]
    # Preserve the surrounding clock ordering so this hits the exclusive
    # budget predicate, not a simpler reversed-clock rejection.
    late = replace_time(gate, "g1", "consumeUs", g, expiry)
    late = replace_time(late, "g1", "nowUs", g, expiry)
    late = replace_time(late, "j1", "uptimeUs", p, expiry + 1)
    cases.append(("exact deadline", late, audio, stop))
    for label, gblob, ablob, sblob in cases:
        require((gblob, ablob, sblob) != (gate, audio, stop),
                f"mutation {label} did not exercise comparator")
        try:
            verify(gblob, ablob, sblob, spec, pcm, want)
        except ValueError:
            print(f"PASS rejected {label}")
        else:
            raise ValueError(f"accepted corrupted fixture: {label}")


def main():
    directory = Path(sys.argv[1])
    tool = Path(sys.argv[2]).resolve()
    spec = json.loads((directory / "T069-p1g1.json").read_bytes())
    pcm = json.loads((directory / "pcm1.json").read_bytes())
    samples = runpy.run_path(str(directory / "pcm1-samples.py"))
    device = bytes.fromhex(spec["deviceHex"])
    config = b"".join(bytes.fromhex(value) for _, value in spec["configBlocks"])
    want = samples["burst"](1)
    require((len(device), len(config), len(want)) == (18, 127, 6144) and
            spec["configBlocks"] == pcm["configBlocks"] and
            spec["clockControls"] == pcm["clockControls"] and
            sha256(want).hexdigest() == spec["epoch1P_SHA256"], "frozen descriptor/sample geometry")
    require(exported(tool, "--device") == device and exported(tool, "--config") == config,
            "actual Device/config descriptor bytes differ")
    for mode, (_, _, value) in zip(("cur", "range", "valid"), spec["clockControls"]):
        require(exported(tool, "--clock", mode) == bytes.fromhex(value), f"actual clock {mode}")

    gate = exported(tool, "--gate")
    audio = exported(tool, "--burst", "1")
    stop = exported(tool, "--stop-blocked")
    s, grant, consume, p64 = verify(gate, audio, stop, spec, pcm, want)
    print(f"PASS fake gate G0={s}, grant={grant}, SET1={consume}; "
          f"separate stop p64={p64}; {len(audio)} exact fake PCM bytes sha256={sha256(audio).hexdigest()}")
    negatives(gate, audio, stop, spec, pcm, want)
    print("Host fake only: no exclusive native claim, EP0/ISO, armed retirement or restart result")


if __name__ == "__main__":
    main()
