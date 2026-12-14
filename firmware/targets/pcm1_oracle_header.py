"""Check actual host-fake exports against frozen independent T034 bytes."""
from hashlib import sha256
import json
from pathlib import Path
import runpy
import struct
import subprocess
import sys


def require(condition, label):
    if not condition:
        raise ValueError(f"T034 host oracle: {label}")


def check_bytes(actual, expected, digest, what):
    require(sha256(expected).hexdigest() == digest, f"{what}: frozen bytes/digest differ")
    if actual != expected:
        first = next((i for i, (a, b) in enumerate(zip(actual, expected)) if a != b),
                     min(len(actual), len(expected)))
        raise ValueError(f"{what}: first mismatch at byte {first}; "
                         f"actual={len(actual)}, expected={len(expected)}")
    print(f"{what}: {len(actual)} bytes sha256={sha256(actual).hexdigest()}")


def exported(tool, *args):
    return subprocess.run([str(tool), *args], capture_output=True, check=True,
                          timeout=10).stdout


def compare_negative(mutated, expected, name):
    try:
        # Keep the independent expected data fixed.
        check_bytes(mutated, expected, sha256(expected).hexdigest(), name)
    except ValueError:
        print(f"PASS rejected {name}")
        return
    raise ValueError(f"comparator accepted {name}")


def statuses(spec, frame_bytes, oracle):
    """The Device emitter cannot choose this word order or expected relations."""
    words = spec["snapLE32"]
    require(len(words) == 64 == len(set(words)) and len(frame_bytes) == 4 * 256,
            "expected four full EP0 receipts")
    result = []
    for i, tag in enumerate((1, 2, 3, 4)):
        raw = frame_bytes[i*256:(i+1)*256]
        s = dict(zip(words, struct.unpack("<64I", raw)))
        require(raw[:4] == b"P1S1" and s["challenge16"] == tag, "magic/tag")
        require(s["effectiveConfig"] == 1 and not (s["reserved0"] or s["reserved1"]),
                "configuration/reserved")
        require(not any(s[k] for k in ("faultBits", "nAmbiguous", "lateOldEvents",
                                       "nProvenCancel", "cancelAckTicket", "nQueuedRefs")),
                "unexpected health/queue/cancel indicator")
        counters = (s["nArm"], s["nHwComplete"], s["nSwConsumed"], s["preloadCount"])
        require(counters == ((0, 0, 0, 0) if not i else (65, 64, 64, 65)),
                "pristine/old stream accounting or subsequent arm")
        if not i:
            require(not any(s[k] for k in ("asAlt", "lastEpoch", "lastStopDisposition",
                                           "lastStopEpoch", "live.ticket", "firstTicket",
                                           "activeStartOrd", "refusedOpenCount")),
                    "baseline is not pristine alt0")
            result.append(s)
            continue
        require(s["lastEpoch"] == 1 and s["firstEpoch"] == 1 and s["firstP"] == 0
                and s["firstLen"] == 96 and s["firstSampleBits"] ==
                struct.unpack_from("<H", oracle["packet"](1, 0))[0],
                "actual first sample and epoch")
        require(0 < s["activeStartOrd"] < s["firstArmOrd"] < s["firstIrqOrd"] <
                s["firstConsumedOrd"] <= s["eventOrdinal"], "first owner order")
        require(s["firstTicket"] == s["firstIrqTicket"] == s["firstConsumedTicket"] != 0,
                "first owner tickets")
        result.append(s)
    pristine, a, b, c = result
    uptime = lambda s: s["uptimeUsLo"] | s["uptimeUsHi"] << 32
    require(0 < uptime(pristine) < uptime(a) < uptime(b) < uptime(c), "same-boot time order")
    require(all(pristine[k] == a[k] == b[k] == c[k] != 0
                for k in ("busResetSeq", "mountSeq")),
            "same configured epoch context")
    require(a["asAlt"] == 1 and b["asAlt"] == c["asAlt"] == 0,
            "old arm, stop and denied reopen alt")
    require(a["lastIrqTicket"] == a["lastConsumedTicket"] != 0 and
            a["lastConsumedTicket"] < a["live.ticket"], "last completion / next p64")
    require((a["live.epoch"], a["live.p"], a["live.bank"], a["live.len"],
             a["live.epFlags"], a["live.bufStatus"]) == (1, 64, 0, 96, 1, 0) and
            a["live.bankCtrl16"] & 0x87FF == 0x8460, "pre-stop actual p64 ownership")
    require(all(a[k] == b["stopEntry." + k.split(".")[1]]
                for k in a if k.startswith("live.")),
            "mismatched old ticket or bank at entry")
    require(b["lastStopDisposition"] == c["lastStopDisposition"] == 4 and
            b["lastStopEpoch"] == c["lastStopEpoch"] == 1, "not RETIRE_BLOCKED")
    require(a["firstConsumedOrd"] < b["stopEntryOrd"] < b["fenceOrd"] <=
            b["eventOrdinal"] <= c["eventOrdinal"], "stop/fence order")
    require(b["stopHwOwnedMask"] == 1 and not b["stopRefsAtEntry"] and
            (b["fenceOwnedMask"] or b["fenceBufStatus"] or b["fenceOldRefs"]),
            "blocked requires observable unresolved state")
    require(not any(b[k] for k in ("terminalTicket", "terminalIrqTicket",
                                   "terminalConsumedTicket")), "no proven terminal")
    retain = words[words.index("stopEntry.ticket"):words.index("cancelAckTicket")+1]
    require(all(b[k] == c[k] for k in retain) and
            b["activeStartOrd"] == c["activeStartOrd"] == a["activeStartOrd"] and
            b["firstTicket"] == c["firstTicket"] == a["firstTicket"] and
            c["refusedOpenCount"] == b["refusedOpenCount"] + 1,
            "STOP evidence lost, re-prime or no explicit refusal")


def probe_status(tool, spec, oracle):
    raw = exported(tool, "--stop-blocked")
    statuses(spec, raw, oracle)
    print("PASS exact serialized fake EP0 observations: armed p64, retained blocked STOP, no re-prime")
    for section, word, value in ((2, "stopEntry.ticket", 0), (3, "asAlt", 1),
                                 (3, "nArm", 66), (3, "challenge16", 3),
                                 (2, "terminalTicket", 65)):
        mutated = bytearray(raw)
        offset = section*256 + 4*spec["snapLE32"].index(word)
        struct.pack_into("<I", mutated, offset, value)
        try:
            statuses(spec, mutated, oracle)
        except ValueError:
            print(f"PASS rejected mutated fake receipt {word}")
        else:
            raise ValueError(f"snapshot comparator accepted {word}")


def main():
    directory = Path(sys.argv[1])
    tool = Path(sys.argv[2]).resolve()
    release = json.loads((directory / "T034-release.json").read_bytes())
    spec = json.loads((directory / "pcm1.json").read_bytes())
    oracle = runpy.run_path(str(directory / "pcm1-samples.py"))
    device = bytes.fromhex(spec["deviceHex"])
    config = b"".join(bytes.fromhex(value) for _, value in spec["configBlocks"])
    require((len(device), len(config)) == (18, 127) and
            spec["snapshotBytes"] == 256 and spec["packetsPerCapture"] == 64 and
            spec["framesPerPacket"] == 48 and spec["packetBytes"] == 96,
            "wrong profile geometry")
    check_bytes(exported(tool, "--device"), device, release["deviceDescriptorSHA256"],
                "Device descriptor")
    cfg_got = exported(tool, "--config")
    check_bytes(cfg_got, config, release["configDescriptorSHA256"], "Config descriptor")
    require(len(spec["clockControls"]) == 3, "wrong clock oracle")
    for mode, (name, setup, reply) in zip(("cur", "range", "valid"), spec["clockControls"]):
        want = bytes.fromhex(reply)
        control = bytes.fromhex(setup)
        require(len(control) == 8 and int.from_bytes(control[-2:], "little") == len(want),
                "clock oracle request/reply size mismatch")
        check_bytes(exported(tool, "--clock", mode), want, sha256(want).hexdigest(),
                    f"Clock {name}")
    for e in range(1, 16):
        want = oracle["burst"](e)
        got = exported(tool, "--burst", str(e))
        require(len(want) == 64*96, "bad burst oracle size")
        check_bytes(got, want, release["expected6144ByteBurstSHA256"][str(e)],
                    f"Epoch {e}, 64 ordered fake packets")
        if e == 1:
            first = got
    wrong_desc = bytearray(cfg_got)
    wrong_desc[-1] ^= 1
    compare_negative(wrong_desc, config, "one changed descriptor byte")
    compare_negative(first[:-1], first, "truncated PCM burst")
    compare_negative(first[96:192] + first[:96] + first[192:], first, "exchanged packets")
    compare_negative(oracle["burst"](2), first, "wrong sample epoch")
    probe_status(tool, spec, oracle)
    print("Standalone host fake only; no native ISO, hardware stop/retirement or restart evidence")


if __name__ == "__main__":
    main()
