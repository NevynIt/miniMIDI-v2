#!/usr/bin/env python3
"""O001/T043 acquire-only, versioned from T026 for frozen T042 J2 readiness. Native use requires a separate PM handoff.
There is no loader, reset, host-event source qualification, or retry.
"""
import argparse
import errno
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import secrets
import select
import stat
import struct
import sys
import time

RELEASE_SHA = "297487434b3a7eb04b846f478d45cd0a6c3ec17939ae490d5eb1053af37e36a8"
ORACLE_SHA = "d6916e08968164f248729c9ce1c3419f7f8b0d7d861779127de4826b26f95599"
AMEND_RELEASE = "f146d71e7864fad09d0c2d35b23f704313651015bc513c88ee1f743fe6614f04"
AMEND_SHA = "92f28eec3146117bf6b3bc668eab7d3943cf955cc6a3653fd7b1e9fd96dcd46c"
AMEND_ID = "O001-T042-J2-v1"
AMEND_DOC = "638ba5b6a0eb73806d4345362d829071d8de0e9e41b7a81084b978242122624a"
UF2_SHA = "15cb236fba9a251d4cfaa5c149e25263f67c83f9ea33bff928eddf7429c47b6c"
ATTEMPTS, GAP_US, BUDGET_US = 5, 25_000, 2_000_000
A1, MARKER = "903c51", "9f3213"
T007_SHA = "05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9"
PROFILE = dict(path="3-1", vid="cafe", pid="4009", serial="5044187858B16B0C",
               product="MiniMIDI V2 Reentry YD r2v1", bcdDevice="0201", config=1)
BOUNDS = dict(responseUs=2_000_000, quietUs=250_000, addUs=10_000_000, nodesUs=10_000_000,
              localPollUs=20_000)
PORT_SYS = Path("/sys/bus/usb/devices/3-1")
WATCH_GAP = "T020: no qualified loss-aware M5 host event stream; local observations are not authoritative REMOVE/ADD"
RESET_FIELDS = ("resetQueued", "resetApplied", "mounts", "appliedAtMount", "onOrder", "lastQueueOrder",
                "lastApplyOrder", "mountOrder", "admitOrder")
TIME_FIELDS = ("savedUs", "replayUs", "offUs", "onUs")
POLL_BAD = select.POLLERR | select.POLLHUP | select.POLLNVAL


def us():
    return time.monotonic_ns() // 1000


def require(test, why):
    if not test:
        raise ValueError(why)


def verified(path, digest):
    data = Path(path).read_bytes()
    require(hashlib.sha256(data).hexdigest() == digest, f"wrong SHA-256 for {path}")
    return data


def inputs(release, oracle):
    rel = json.loads(verified(release, RELEASE_SHA))
    require(rel["release"] == "O001-T023-v1" and rel["sha256"]["T023-oracle.json"] == ORACLE_SHA,
            "release/oracle link mismatch")
    spec = json.loads(verified(oracle, ORACLE_SHA))
    require(spec["version"] == "T023-v1" and len(spec["headerLE32"]) == 41 and len(spec["rows6LE32"]) == 23,
            "unexpected frozen oracle shape")
    return spec


def amendment(release, json_path, doc):
    rel = json.loads(verified(release, AMEND_RELEASE))
    require(rel == {"release": AMEND_ID, "sha256": {"T042-J2-v1.md": AMEND_DOC,
                                                   "T042-J2-v1.json": AMEND_SHA}}, "bad amendment manifest")
    verified(doc, AMEND_DOC)
    a = json.loads(verified(json_path, AMEND_SHA))
    require((a["id"], a["baseRelease"], a["baseOracle"], a["candidateUf2"],
             a["maxAttempts"], a["minimumGapAfterBOnlyUs"], a["aggregateDeadlineFromA1WriteReturnUs"],
             a["additionalPlannedTags"], a["oneA1WriteHex"]) ==
            (AMEND_ID, RELEASE_SHA, ORACLE_SHA, UF2_SHA, ATTEMPTS, GAP_US, BUDGET_US, ATTEMPTS-1, A1),
            "amendment constants mismatch")
    return a


def make_plan(meta, spec):
    profile, candidate, generation, refs = [meta[k] for k in ("profile", "candidate", "generation", "refs")]
    require(profile == PROFILE, "not the T023 native profile (never use the incumbent T013)")
    require(set(generation) == set(PROFILE) | {"bus", "address"} and
            {k: generation[k] for k in PROFILE} == PROFILE and generation["bus"] == 3 and
            type(generation["address"]) is int and 1 <= generation["address"] <= 127, "wrong initial generation")
    require(isinstance(candidate.get("build"), str) and candidate["build"].strip(), "missing exact build ID")
    for k in ("uf2Sha256", "nativeElfSHA256", "buildManifestSHA256", "descriptorSHA256"):
        require(re.fullmatch(r"[a-f0-9]{64}", candidate.get(k, "")), f"missing {k}")
    require(candidate["uf2Sha256"] == UF2_SHA, "wrong T042 candidate UF2")
    for k in ("buildLoad", "linkedResetProof", "oracle", "loadLifecycleControl", "hostEvents", "hostCoverage"):
        require(k in refs and (refs[k] is None or isinstance(refs[k], str)), f"missing refs.{k}")
    require(all(refs[k] and refs[k].strip() for k in ("buildLoad", "linkedResetProof", "oracle")),
            "missing load/marker/oracle reference")
    # Event coverage is imported for separate review, never inferred from FD indices or a local poll.
    supplied = [bool(refs[k]) for k in ("loadLifecycleControl", "hostEvents", "hostCoverage")]
    require(all(supplied) or not any(supplied), "partial host control/events/coverage refs")
    k = secrets.randbelow(2**64 - 1) + 1
    tags = []
    while len(tags) < 7 + ATTEMPTS - 1:
        j = f"{secrets.randbelow(2**32):08X}"
        if j not in tags:
            tags.append(j)
    steps = []
    for row in spec["steps"]:
        if m := re.fullmatch(r"READ J([0-6])(?: \(.*\))?", row):
            n = int(m[1])
            if n == 2:
                steps.append(dict(kind="j2-ready", stage="J2", n=2))
            else:
                steps.append(dict(kind="read", stage=f"J{n}", n=n, txHex=f"R {tags[n]}\n".encode().hex()))
        elif row == "ARM K":
            steps.append(dict(kind="arm", stage="arm", txHex=f"A {k:016X}\n".encode().hex(),
                              rxHex=f"K {k:016X}\n".encode().hex()))
        elif m := re.fullmatch(r"MIDI TX ([0-9A-F]{6})(?: / RX ([0-9A-F]{6}))?", row):
            steps.append(dict(kind="midi", stage=row, txHex=m[1].lower(), rxHex=m[2].lower() if m[2] else None))
        elif row == "host REMOVE/ADD + fresh opens; no MCU reset, no ARM":
            steps.append(dict(kind="cut", stage="reopen"))
        elif row in ("quiet 250ms", "quiet 250ms, close"):
            steps.append(dict(kind="quiet", stage="J5-to-J6" if row == "quiet 250ms" else "tail"))
        else:
            raise ValueError(f"unrecognized frozen oracle step: {row}")
    return dict(candidate=candidate, profile=profile, generation=generation, refs=refs,
                releaseSHA256=RELEASE_SHA, oracleSHA256=ORACLE_SHA, K=f"{k:016X}", tags=tags[:7], collectorVersion="T043-v1",
                j2Ready=dict(id=AMEND_ID, extraTags=tags[7:], releaseSHA256=AMEND_RELEASE,
                             amendmentSHA256=AMEND_SHA, documentSHA256=AMEND_DOC),
                bounds=dict(BOUNDS), steps=steps)


def decode_snapshot(raw, spec):
    require(len(raw) >= 164 and raw[:4] == b"R2S1", "bad R2S1 snapshot magic/header")
    h = dict(zip(spec["headerLE32"], struct.unpack_from("<41I", raw)))
    n = h["nrow"]
    require(n <= 32 and len(raw) == 164 + n * 24, "bad declared snapshot frame boundary")
    rows = [list(x) for x in struct.iter_unpack("<6I", raw[164:])]
    for k in ("token", "uptimeUs", *TIME_FIELDS):
        h[k] = h[k + "Lo"] + (h[k + "Hi"] << 32)
    return h, rows


def frame_length(frame, framing):
    if framing == 3:
        return 3
    if framing == 19:
        if len(frame) >= 2:
            require(frame[:2] == b"K ", "malformed ARM reply (or CDC NACK)")
        return 19
    require(framing == "R2S1", "invalid frame selector")
    if len(frame) >= 4:
        require(frame[:4] == b"R2S1", "malformed binary snapshot magic (or CDC NACK)")
    if len(frame) < 164:
        return None
    n, = struct.unpack_from("<I", frame, 160)
    require(n <= 32, f"invalid snapshot nrow {n}")
    return 164 + 24 * n


class OracleGuard:
    """Fail closed before subsequent writes; not the independent T027 verdict."""
    def __init__(self, spec, plan):
        self.spec, self.plan, self.g, self.snapshots = spec, plan, None, []

    def accept(self, n, raw, frame_index, issued=None):
        h, rows = decode_snapshot(raw, self.spec)
        labels = self.spec["snapshotColumns"]
        item = dict(zip(labels, self.spec["snapshots"][n]))
        if n == 0:
            self.g = h["liveG"]
            require(1 <= self.g < 0xffffffff, "invalid initial generation or next would wrap")
        g = self.g
        def value(x):
            return {"g": g, "g+1": g + 1}.get(x, x)
        require(n == len(self.snapshots) and item["read"] == f"J{n}", "READ order mismatch")
        for a,b in (("phase","phase"),("nrow","nrow"),("musicRX","rx"),("wireRouterCalls","wireRouterCalls"),
                    ("musicTX","tx"),("xMask","xMask"),("staged","staged"),("cancelled","cancelled"),
                    ("injected","injected"),("liveG","liveG")):
            require(h[a] == value(item[b]), f"J{n} {a}: expected {value(item[b])}, got {h[a]}")
        require(rows == [[value(x) for x in row] for row in self.spec["rows6LE32"][:item["nrow"]]],
                f"J{n} incorrect causal row prefix")
        require(h["challenge"] == int(self.plan["tags"][n] if issued is None else issued, 16), f"J{n} wrong CDC challenge")
        require([h[k] for k in ("intent","rev","enable","fault","slotFull","staleSinkCalls","cdcDiscardBytes")] ==
                [1,1,1,0,0,0,0], f"J{n} bad Session or sticky health")
        require(h["armG"] == (g if n else 0) and h["token"] == (int(self.plan["K"], 16) if n else 0),
                f"J{n} bad ARM token/generation")
        require(h["uptimeUs"] > 0, f"J{n} zero uptime")
        if n:
            prev = self.snapshots[-1]
            require(h["uptimeUs"] > prev["header"]["uptimeUs"] and rows[:len(prev["rows"])] == prev["rows"],
                    f"J{n} uptime regressed or old rows changed")
        if n <= 3:
            require(all(h[k] == 0 for k in (*TIME_FIELDS, *RESET_FIELDS)), f"J{n} premature cut witness")
        else:
            require(self.snapshots[3]["header"]["uptimeUs"] <= h["savedUs"] == h["replayUs"] <=
                    h["offUs"] < h["onUs"] <= h["uptimeUs"], f"J{n} invalid cut timestamps")
            require(1_000_000 <= h["onUs"] - h["offUs"] <= 1_500_000, f"J{n} invalid device off duration")
            require(h["resetQueued"] == h["resetApplied"] == h["appliedAtMount"] >= 1 and h["mounts"] == 1 and
                    0 < h["onOrder"] < h["lastQueueOrder"] < h["lastApplyOrder"] < h["mountOrder"] < h["admitOrder"],
                    f"J{n} missing or inconsistent reset/config fence")
            if n > 4:
                base = self.snapshots[4]["header"]
                require(all(h[k] == base[k] for k in (*TIME_FIELDS, *RESET_FIELDS)), f"J{n} changed cut fence")
        self.snapshots.append(dict(stage=f"J{n}", frameIndex=frame_index, header=h, rows=rows))


def classify_j2(raw, j1, tag, prev_uptime, spec):
    """Compare every stable header word and preserve the original B row bytes."""
    h, _ = decode_snapshot(raw, spec)
    require(h["challenge"] == int(tag, 16), "J2 bad current challenge")
    require(h["uptimeUs"] > prev_uptime, "J2 duplicate/regressive uptime")
    common = ("challenge", "uptimeUsLo", "uptimeUsHi")
    if len(raw) == 188:
        require(all(raw[i*4:i*4+4] == j1[i*4:i*4+4] for i,k in enumerate(spec["headerLE32"])
                    if k not in common) and raw[164:] == j1[164:], "J2 B-only snapshot drift")
        return "WAIT_B", h["uptimeUs"]
    require(len(raw) == 260, "J2 is neither exact B-only nor ready size")
    changes = common + ("phase", "musicRX", "wireRouterCalls", "xMask", "nrow")
    require(all(raw[i*4:i*4+4] == j1[i*4:i*4+4] for i,k in enumerate(spec["headerLE32"])
                if k not in changes) and raw[164:188] == j1[164:], "J2 READY stable fields or B row drift")
    # OracleGuard.accept(2) additionally checks all four exact causal row words
    # and every changed runtime predicate against the frozen oracle.
    return "READY_A1", h["uptimeUs"]


class J2Deadline(TimeoutError):
    pass


class Transport:
    """Hold only one epoch at a time; raw byte rows are never discarded."""
    def __init__(self, session, receipt, backend):
        self.s, self.r, self.b = session, receipt, backend
        self.fds = {"midi": session["fds"]["midi"], "cdc": session["fds"]["cdc"]}

    def raw(self, op, role, returned=None, **data):
        x = dict(op=op, role=role, epoch=self.s["epoch"], openId=self.s["handles"][role]["openId"],
                 fd=self.fds[role], us=us() if returned is None else returned, **data)
        self.r["io"].append(x)
        return len(self.r["io"]) - 1

    def frame(self, role, direction, stage, data, count, segments):
        self.r["frames"].append(dict(direction=direction, role=role, stage=stage, epoch=self.s["epoch"],
                                      openId=self.s["handles"][role]["openId"], us=us(),
                                      hex=data.hex(), transferred=count, segments=segments))
        return len(self.r["frames"]) - 1

    def guard(self, j2=False):
        self.b.guard(self.s)
        if j2 and hasattr(self.b, "j2_observer_guard"):
            self.b.j2_observer_guard()

    def send(self, role, stage, data, deadline=None):
        self.guard(deadline is not None)
        start = us()
        if deadline is not None and start >= deadline:
            raise J2Deadline(f"{stage}: no residual time before write")
        try:
            n = os.write(self.fds[role], data)
            returned = us()
        except OSError as e:
            returned = us()
            self.raw("write", role, returned=returned, stage=stage, startUs=start, hex=data.hex(), requested=len(data),
                     count=None, errno=e.errno, error=str(e))
            raise
        i = self.raw("write", role, returned=returned, stage=stage, startUs=start, hex=data.hex(), requested=len(data),
                     count=n, actualHex=data[:n].hex())
        require(n == len(data), f"{stage}: short write {n}/{len(data)}; outcome ambiguous, no retry")
        fi = self.frame(role, "TX", stage, data, n, [dict(ioIndex=i, offset=0, bytes=n)])
        if deadline is not None and returned >= deadline:
            raise J2Deadline(f"{stage}: write left no residual time for reply")
        return fi, returned

    def readiness(self, milliseconds):
        poller = select.poll()
        poller.register(self.fds["midi"], select.POLLIN)
        poller.register(self.fds["cdc"], select.POLLIN)
        names = {fd: role for role, fd in self.fds.items()}
        return [(names[fd], flags) for fd, flags in poller.poll(milliseconds)]

    def read_chunk(self, role, stage):
        start = us()
        try:
            data = os.read(self.fds[role], 1024)
            returned = us()
        except OSError as e:
            returned = us()
            self.raw("read", role, returned=returned, stage=stage, startUs=start, requested=1024, count=None, errno=e.errno, error=str(e))
            if isinstance(e, BlockingIOError):
                return None, None
            raise
        i = self.raw("read", role, returned=returned, stage=stage, startUs=start, requested=1024, count=len(data), hex=data.hex())
        return i, data

    def receive(self, role, stage, framing, deadline, strict=False):
        buf, chunks = bytearray(), []
        try:
            while True:
                self.guard(strict)
                left = deadline - us()
                if left <= 0:
                    if role is None:
                        return None, None
                    self.raw("timeout", role, stage=stage, partialHex=buf.hex())
                    raise (J2Deadline if strict else TimeoutError)(f"{stage}: {role} deadline; {len(buf)} partial bytes")
                # Floor the amended poll duration so it never rounds past the
                # residual budget. Below 1 ms this is a bounded nonblocking poll.
                ms = min(20, left//1000 if strict else (left+999)//1000)
                bad = []
                started = us()
                try:
                    ready = self.readiness(ms)
                except OSError as e:
                    if strict:
                        self.raw("poll-failed", role or "cdc", stage=stage, startUs=started, timeoutMs=ms,
                                 errno=e.errno, error=str(e))
                    raise
                if strict:
                    self.raw("poll", role or "cdc", stage=stage, startUs=started, timeoutMs=ms, ready=ready)
                for ready_role, flags in ready:
                    if flags & select.POLLIN:
                        i, data = self.read_chunk(ready_role, stage)
                        if data is not None:
                            if not data:
                                bad.append(f"{ready_role} EOF")
                            elif role != ready_role:
                                self.r["residual"].append(dict(stage=stage, ioIndex=i, role=ready_role, hex=data.hex()))
                                bad.append(f"unexpected {ready_role} bytes")
                            else:
                                chunks.append((i, len(data)))
                                buf.extend(data)
                    if flags & POLL_BAD:
                        self.raw("poll-error", ready_role, stage=stage, flags=flags)
                        bad.append(f"{ready_role} poll flags {flags:#x}")
                require(not bad, f"{stage}: {'; '.join(bad)}")
                if role is None:
                    continue
                count = frame_length(buf, framing)
                if count is not None and len(buf) >= count:
                    if not strict:
                        require(us() <= deadline, f"{stage}: frame observed after deadline")
                    left, parts = count, []
                    for i, n in chunks:
                        if left == 0:
                            break
                        used = min(left, n)
                        parts.append(dict(ioIndex=i, offset=0, bytes=used))
                        left -= used
                    data = bytes(buf[:count])
                    ident = self.frame(role, "RX", stage, data, count, parts)
                    del buf[:count]
                    require(not buf, f"{stage}: unexpected trailing bytes")
                    if strict and self.r["io"][parts[-1]["ioIndex"]]["us"] > deadline:
                        raise J2Deadline(f"{stage}: final read returned after deadline")
                    return ident, data
        finally:
            if buf:
                self.r["residual"].append(dict(stage=stage, role=role, hex=buf.hex(),
                                               contributingIO=[i for i, _ in chunks]))

    def quiet(self, stage, duration):
        t = us()
        row = dict(stage=stage, epoch=self.s["epoch"], startUs=t, requiredUs=duration, state="incomplete")
        self.r["quietWindows"].append(row)
        try:
            self.receive(None, stage, None, t+duration)
        except (OSError, ValueError) as e:
            row["error"] = str(e)
            raise
        else:
            row["state"] = "complete"
        finally:
            row["endUs"] = us()


    def j2_clean_start(self, stage):
        self.guard(True)
        started = us()
        try:
            ready = self.readiness(0)
        except OSError as e:
            self.raw("poll-failed", "cdc", stage=stage, startUs=started, timeoutMs=0, errno=e.errno, error=str(e))
            raise
        self.raw("poll", "cdc", stage=stage, startUs=started, timeoutMs=0, ready=ready)
        bad = []
        for role, flags in ready:
            if flags & select.POLLIN:
                i, data = self.read_chunk(role, stage)
                if data is not None:
                    if data:
                        self.r["residual"].append(dict(stage=stage, ioIndex=i, role=role, hex=data.hex()))
                    bad.append(f"{role} unexpected bytes or EOF before J2 query")
            if flags & POLL_BAD:
                self.raw("poll-error", role, stage=stage, flags=flags)
                bad.append(f"{role} poll flags {flags:#x}")
        require(not bad, f"{stage}: {'; '.join(bad)}")

    def inspect_cut(self, stage, reported):
        """Post-marker only. No more old writes. Read any unexpectedly delivered bytes."""
        for role, flags in self.readiness(0):
            if flags & select.POLLIN:
                i, data = self.read_chunk(role, stage)
                if data:
                    self.r["residual"].append(dict(stage=stage, ioIndex=i, role=role, hex=data.hex()))
                    raise ValueError("unexpected data on old handle after the marker")
            if flags & POLL_BAD and role not in reported:
                self.raw("cut-old-poll", role, stage=stage, flags=flags)
                reported.add(role)
            require(not flags & select.POLLNVAL, "old fd unexpectedly invalid before controlled close")


def j2_series(t, r, plan, spec, guard):
    j = r["j2Ready"]
    require(j["t0"] is not None and len(guard.snapshots) == 2, "J2 lacks committed J1 or single full A1")
    j1 = bytes.fromhex(r["frames"][guard.snapshots[1]["frameIndex"]]["hex"])
    prev_uptime = guard.snapshots[1]["header"]["uptimeUs"]
    tags = [plan["tags"][2], *plan["j2Ready"]["extraTags"]]
    require(len(plan["tags"]) == 7 and len(tags) == ATTEMPTS and
            len(set(plan["tags"] + tags[1:])) == 11 and
            all(re.fullmatch(r"[0-9A-F]{8}", tag) for tag in plan["tags"] + tags[1:]),
            "invalid precommitted probe schedule")
    due, end = j["t0"], j["D"]
    j["result"] = "IN_PROGRESS"
    for i, tag in enumerate(tags, 1):
        stage = f"J2#{i}"
        row = dict(i=i, tag=tag, requestFrame=None, replyFrame=None, outcome=None)
        cursor, io_cursor = len(r["frames"]), len(r["io"])
        try:
            if due >= end:
                raise J2Deadline(f"{stage}: no time for an allowable probe")
            if i > 1:
                t.receive(None, f"{stage}-spacing", None, due, strict=True)
            if us() >= end:
                raise J2Deadline(f"{stage}: deadline before probe")
            # Pending unsolicited traffic while waiting or immediately before
            # serving the next one-shot query is a fault, never flushed.
            t.j2_clean_start(f"{stage}-before-write")
            _, sent = t.send("cdc", stage, f"R {tag}\n".encode(), deadline=end)
            fi, data = t.receive("cdc", stage, "R2S1", min(end, sent+plan["bounds"]["responseUs"]), strict=True)
            t.guard(True)
            classification, prev_uptime = classify_j2(data, j1, tag, prev_uptime, spec)
            if classification == "READY_A1":
                t.j2_clean_start(f"{stage}-ready-boundary")
                guard.accept(2, data, fi, issued=tag)
                row["outcome"] = classification
                j.update(winner=i, result=classification)
                return
            row["outcome"] = classification
            io_i = r["frames"][fi]["segments"][-1]["ioIndex"]
            due = r["io"][io_i]["us"] + GAP_US
        except (OSError, ValueError, KeyError) as e:
            j["result"] = "J2_DEADLINE" if isinstance(e, J2Deadline) else "INVALID"
            row["outcome"] = j["result"]
            raise
        finally:
            # Partial TX/RX remains in original raw rows; only actual
            # attempted write syscalls enter the dynamic series.
            if any(raw["op"] == "write" and raw["stage"] == stage for raw in r["io"][io_cursor:]):
                j["attempted"].append(row)
            for f in range(cursor, len(r["frames"])):
                frame = r["frames"][f]
                if frame["stage"] == stage:
                    row["requestFrame" if frame["direction"] == "TX" else "replyFrame"] = f
    j["result"] = "J2_LIMIT"
    raise ValueError("J2_LIMIT: five valid B-only replies (no inference that A1 never arrived)")


def active_sysfs():
    """Identity snapshot only, not a Linux USB lifecycle event."""
    try:
        # lstat(paths) is not sufficient: resolve the actual per-generation device inode.
        d = PORT_SYS.resolve(strict=True)
        s = d.stat()
        names = ("busnum","devnum","idVendor","idProduct","serial","product","bConfigurationValue")
        vals = {k: (d/k).read_text().rstrip("\n") for k in names}
        # Disconnection can race the read; do not report mixed generations as a snapshot.
        v = (d/"devnum").read_text().strip()
        require(v == vals["devnum"] and d.stat().st_ino == s.st_ino, "sysfs generation changed during read")
        return dict(state="present", devPath=str(d), inode=s.st_ino, **vals)
    except FileNotFoundError:
        if not PORT_SYS.exists():
            return dict(state="absent")
        return dict(state="incomplete")


def check_local(actual, generation):
    names = dict(idVendor="vid", idProduct="pid", serial="serial", product="product",
                 bConfigurationValue="config", busnum="bus", devnum="address")
    require(actual["state"] == "present" and
            all(actual[k] == str(generation[x]) for k,x in names.items()), "native USB parent/config/identity changed")


def zero_probe():
    p = Path("/sys/bus/usb/devices/3-2")
    fields = ("busnum","devnum","idVendor","idProduct","serial","product")
    vals = {k: (p/k).read_text().rstrip("\n") for k in fields}
    require([vals[k] for k in ("busnum","idVendor","idProduct","serial","product")] ==
            ["3","2e8a","000c","5044466888A8CC1C","Debugprobe on Pico (CMSIS-DAP)"], "wrong Zero probe identity")
    return dict(path="3-2", **vals)


class NativeBackend:
    """Reads native endpoints in acquire mode only, after exact profile and provenance checks."""
    def __init__(self, helper, receipt, plan):
        self.h, self.r, self.plan = helper, receipt, plan
        self.zero = zero_probe()
        self.r["probeBefore"] = self.zero
        self.monitor = helper.Monitor()
        self.startMonitorErrors = len(self.monitor.errors)
        self.next_id = 1

    def drain(self):
        self.monitor.drain()

    def guard(self, session, observe_events=True):
        self.drain()
        if observe_events:
            seen = len(self.monitor.events)
            require(seen == session["monitorOffset"], "unexpected local kernel target uevent in active epoch")
        actual = active_sysfs()
        check_local(actual, session["generation"])
        require(actual["inode"] == session["localParent"]["inode"] and
                actual["devPath"] == session["localParent"]["devPath"], "USB sysfs parent instance changed")
        for role, fd in session["fds"].items():
            m = os.fstat(fd)
            node = Path(session["handles"][role]["node"]).stat()
            require((m.st_rdev,m.st_ino,m.st_dev)==(node.st_rdev,node.st_ino,node.st_dev),
                    f"opened {role} description no longer matches projection")

    def j2_observer_guard(self):
        require(len(self.monitor.errors) == self.startMonitorErrors,
                "local observer reported new loss/error; preserve gap and stop")

    def snapshot(self, generation):
        loc = active_sysfs()
        check_local(loc, generation)
        snap = self.h.snapshot(dict(generation=generation, profile=PROFILE))
        require(hashlib.sha256(bytes.fromhex(snap["descriptorHex"])).hexdigest() ==
                self.plan["candidate"]["descriptorSHA256"], "live device/config descriptor hash disagrees with Builder")
        require(zero_probe() == self.zero, "Zero changed during capture")
        strings = {}
        root = PORT_SYS.resolve(strict=True)
        for iface, value in ((0, "Diagnostics"), (2, "Music")):
            d = (root / f"3-1:1.{iface}").resolve(strict=True)
            require(d.parent == root, f"USB interface {iface} wrong parent")
            raw = (d/"interface").read_bytes()
            require(raw.rstrip(b"\n") == value.encode("ascii"), f"unexpected string for interface {iface}")
            strings[str(iface)] = dict(path=str(d/"interface"), actualHex=raw.hex(), value=value)
        require(active_sysfs() == loc, "USB changed during descriptor/file binding reads")
        return dict(snap, localParent=loc, strings=strings)

    def meta(self, epoch, generation, before, cut_validated=False):
        self.drain()
        if not cut_validated:
            require(not self.monitor.events, "unexpected event before epoch-1 opens")
        s = dict(epoch=epoch, generation=generation, before=before, localParent=before["localParent"],
                 monitorOffset=len(self.monitor.events), handles={}, fds={}, openAttempts=[])
        self.r["epochs"].append({k: s[k] for k in ("epoch", "generation", "before", "handles", "openAttempts")})
        s["archive"] = self.r["epochs"][-1]
        try:
            for role in ("midi", "cdc"):
                b = before["bindings"][role]
                start = us()
                attempt = dict(role=role, node=b["node"], startUs=start)
                s["openAttempts"].append(attempt)
                try:
                    fd = self.h.open_stream(b)
                except (OSError, ValueError) as e:
                    attempt.update(endUs=us(), error=str(e))
                    raise
                s["fds"][role] = fd
                row = s["handles"][role] = dict(openId=self.next_id, fd=fd, node=b["node"],
                                                startUs=start, openUs=us(), sysfsAncestor=b["ancestor"])
                attempt.update(endUs=row["openUs"], openId=row["openId"], fd=fd)
                self.next_id += 1
                stt = os.fstat(fd)
                row.update(rdevMajor=os.major(stt.st_rdev), rdevMinor=os.minor(stt.st_rdev),
                           nodeInode=stt.st_ino, nodeDev=stt.st_dev)
            self.h.raw_acm(s["fds"]["cdc"])
            require(self.snapshot(generation) == before, "parent/endpoint metadata changed while opening")
            self.guard(s)
            return s
        except (OSError, ValueError):
            self.close(s, "open failure")
            raise

    def first(self, plan):
        g = plan["generation"]
        return self.meta(1, g, self.snapshot(g))

    def close(self, session, reason):
        state = session["archive"]
        state["closeReason"] = reason
        for role, fd in list(session["fds"].items()):
            row = session["handles"][role]
            row["closeStartUs"] = us()
            try:
                os.close(fd)
            except OSError as e:
                row["closeError"] = str(e)
                self.r["errors"].append(f"close {role}: {e}")
            finally:
                row["closeUs"] = us()
                del session["fds"][role]

    def finish_epoch(self, s):
        after = self.snapshot(s["generation"])
        s["archive"]["after"] = after
        self.guard(s)
        require(after == s["before"], "active epoch parent/descriptor bindings changed")

    def cut(self, old, tx, plan):
        z = self.r["cut"]
        i = z["markerFrame"]
        marker = self.r["frames"][i]
        require(i == len(self.r["frames"])-1 and marker["epoch"] == old["epoch"] == 1 and
                marker["role"] == "midi" and marker["direction"] == "TX" and
                marker["hex"] == MARKER and marker["transferred"] == 3, "missing semantic marker")
        z.update(markerUs=marker["us"], localSamples=[],
                 observationSource="sysfs sampled + old FD state; not authoritative USB lifecycle")
        departed, fresh = False, None
        deadline = marker["us"] + plan["bounds"]["addUs"]
        reported = set()
        while us() <= deadline:
            self.drain()
            current = active_sysfs()
            z["localSamples"].append(dict(us=us(), **current))
            if not departed and current["state"] == "absent":
                try:
                    tx.inspect_cut("marker-to-old-close", reported)
                except OSError as ex:
                    # Device removal is corroborated by the same-path absent sample; preserve old FD error.
                    if ex.errno not in (errno.EIO, errno.ENODEV, errno.ESHUTDOWN):
                        raise
                    z["expectedOldCloseError"] = str(ex)
                departed = True
                self.close(old, "old 3-1 absent after one-shot marker")
                require(all("closeUs" in row and "closeError" not in row for row in old["handles"].values()),
                        "old endpoint close did not complete")
                z["oldClosedUs"] = max(x["closeUs"] for x in old["handles"].values())
            elif not departed and current["state"] == "present":
                check_local(current, old["generation"])
                require(current["inode"] == old["localParent"]["inode"], "new parent without observed old departure")
                tx.inspect_cut("marker-wait-old", reported)
            elif departed and current["state"] == "present":
                require(current["busnum"] == "3" and current["idVendor"] == PROFILE["vid"] and
                        current["idProduct"] == PROFILE["pid"], "unexpected USB occupant after cut")
                if current["bConfigurationValue"] == "1":
                    gen = dict(PROFILE, bus=3, address=int(current["devnum"]))
                    check_local(current, gen)
                    fresh = current
                    break
            time.sleep(plan["bounds"]["localPollUs"]/1_000_000)
        require(departed and fresh is not None, "no sampled old departure and new configured parent by cut deadline")
        z["freshParent"] = fresh
        z["freshSeenUs"] = us()
        reopen_deadline = z["freshSeenUs"] + plan["bounds"]["nodesUs"]
        while us() <= reopen_deadline:
            self.drain()
            require(active_sysfs() == fresh, "fresh candidate parent changed while waiting for nodes")
            try:
                before = self.snapshot(gen)
            except (OSError, ValueError) as e:
                message = str(e)
                # Rechecking metadata only while nodes come up is not replaying a command.
                if not isinstance(e, FileNotFoundError) and "expected exactly one native endpoint, got []" not in message:
                    raise
                z.setdefault("nodeWait", []).append(dict(us=us(), reason=message))
            else:
                # A partially visible local stream is not a pass, but caught
                # contradictory device-level edges must not be hidden.
                self.drain()
                picked = [e["props"].get("ACTION") for e in self.monitor.events[old["monitorOffset"]:]
                          if e.get("source") == 0 and e.get("props", {}).get("SUBSYSTEM") == "usb"
                          and e["props"].get("DEVTYPE") == "usb_device"
                          and e["props"].get("DEVPATH", "").rsplit("/", 1)[-1] == "3-1"
                          and e["props"].get("ACTION") in ("remove", "add")]
                z["observedUnqualifiedDeviceActions"] = picked
                require(picked in ([], ["remove"], ["add"], ["remove", "add"]),
                        "contradictory/extra device-level USB events during cut")
                z["readyForFreshOpensUs"] = us()
                return self.meta(2, gen, before, cut_validated=True)
            time.sleep(plan["bounds"]["localPollUs"]/1_000_000)
        raise TimeoutError("fresh MIDI/ACM nodes did not bind by deadline")

    def end(self, refs):
        self.monitor.end_capture()
        try:
            self.r["probeAfter"] = zero_probe()
            require(self.r["probeAfter"] == self.zero, "Zero changed since acquisition start")
        except (OSError, ValueError) as e:
            self.r["errors"].append(f"probe final identity: {e}")
        # T020 is not cured here. Authoritative evidence is accepted only from a named
        # independent collector reviewed by Testing, not the incidental local listener.
        names = ("loadLifecycleControl","hostEvents","hostCoverage")
        external = {k: refs[k] for k in names}
        return dict(qualification="external: needs independent review" if all(external.values()) else "unqualified",
                    authoritativeRefs=external,
                    errors=[] if all(external.values()) else [WATCH_GAP],
                    localKernelWatcher=self.monitor.report())


def execute(plan, spec, backend, receipt):
    guard = OracleGuard(spec, plan)
    s = t = None
    receipt["startUs"] = us()
    try:
        s = backend.first(plan)
        t = Transport(s, receipt, backend)
        t.quiet("initial", plan["bounds"]["quietUs"])
        for st in plan["steps"]:
            kind, stage = st["kind"], st["stage"]
            if kind == "read":
                t.send("cdc", stage, bytes.fromhex(st["txHex"]))
                i, data = t.receive("cdc", stage, "R2S1", us()+plan["bounds"]["responseUs"])
                guard.accept(st["n"], data, i)
            elif kind == "j2-ready":
                j2_series(t, receipt, plan, spec, guard)
            elif kind in ("arm","midi"):
                role = "cdc" if kind == "arm" else "midi"
                if kind == "midi" and st["txHex"] == MARKER:
                    require(receipt["j2Ready"]["winner"] is not None and len(guard.snapshots) == 4,
                            "refused semantic marker before exact READY and J3")
                    backend.finish_epoch(s)  # final active epoch-1 binding, before its one-shot marker
                is_a1 = kind == "midi" and st["txHex"] == A1
                if is_a1:
                    require(receipt["j2Ready"]["result"] == "NOT_STARTED", "refused second A1")
                    receipt["j2Ready"]["result"] = "A1_INCOMPLETE"
                fi, returned = t.send(role, stage, bytes.fromhex(st["txHex"]))
                if is_a1:
                    receipt["j2Ready"].update(a1WriteFrame=fi, t0=returned, D=returned+BUDGET_US, result="A1_FULL")
                if kind == "midi" and st["txHex"] == MARKER:
                    receipt["cut"]["markerFrame"] = fi
                if st["rxHex"] is not None:
                    _, data = t.receive(role, stage, 19 if kind == "arm" else 3, us()+plan["bounds"]["responseUs"])
                    require(data.hex() == st["rxHex"], f"{stage}: wrong return frame {data.hex()}")
                # No host reply expected on A1-held or marker; other loops keep polling.
            elif kind == "cut":
                s = backend.cut(s, t, plan)
                t = Transport(s, receipt, backend)
            elif kind == "quiet":
                t.quiet(stage, plan["bounds"]["quietUs"])
        backend.finish_epoch(s)
        receipt["completeTrafficLocal"] = True
    except (OSError, ValueError, KeyError) as e:
        receipt["errors"].append(f"{type(e).__name__}: {e}")
    finally:
        if s and s["fds"]:
            backend.close(s, "dialogue ended" if receipt["completeTrafficLocal"] else "attempt stopped")
        receipt["snapshotsDecoded"] = guard.snapshots
        receipt["lifecycle"] = backend.end(plan["refs"])
        receipt["endUs"] = us()
    return receipt


def empty_receipt():
    return dict(kind="receipt", io=[], frames=[], epochs=[], quietWindows=[], cut={}, residual=[], errors=[],
                completeTrafficLocal=False,
                j2Ready=dict(a1WriteFrame=None, t0=None, D=None, attempted=[], winner=None, result="NOT_STARTED"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native-authorized", action="store_true", help="operator/PM release required; never run for offline prep")
    parser.add_argument("--release", required=True)
    parser.add_argument("--oracle", required=True)
    parser.add_argument("--amend-release", required=True)
    parser.add_argument("--amend-json", required=True)
    parser.add_argument("--amend-doc", required=True)
    parser.add_argument("--meta", required=True)
    parser.add_argument("--t007-helper", required=True)
    args = parser.parse_args()
    require(args.native_authorized, "native opens require separately authorized mode; use t043-selftest.py offline")
    spec = inputs(args.release, args.oracle)
    amendment(args.amend_release, args.amend_json, args.amend_doc)
    plan = make_plan(json.loads(Path(args.meta).read_text()), spec)
    verified(args.t007_helper, T007_SHA)
    mod = importlib.util.spec_from_file_location("t007_helper", args.t007_helper)
    helper = importlib.util.module_from_spec(mod)
    mod.loader.exec_module(helper)
    print(json.dumps(dict(kind="plan", plan=plan, us=us())), flush=True)
    receipt = empty_receipt()
    result = execute(plan, spec, NativeBackend(helper, receipt, plan), receipt)
    print(json.dumps(result, separators=(",", ":")), flush=True)
    return 0 if result["completeTrafficLocal"] and not result["errors"] and not result["lifecycle"]["errors"] else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(json.dumps(dict(kind="error", us=us(), error=str(error))), flush=True)
        sys.exit(2)
