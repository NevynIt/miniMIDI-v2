#!/usr/bin/env python3
"""Frozen T023 model over local socket pairs and fake sysfs. No USB/node/NETLINK opens."""
import importlib.util
import json
import os
from pathlib import Path
import select
import socket
import struct
import threading
import time
import unittest
from unittest.mock import patch

s = importlib.util.spec_from_file_location("collect", Path(__file__).with_name("t026-collect.py"))
a = importlib.util.module_from_spec(s)
s.loader.exec_module(a)
root = Path(__file__).resolve().parent
SPEC = a.inputs(root/"T023-release.json", root/"T023-oracle.json")
G = 49


def plan():
    return a.make_plan(dict(candidate=dict(build="SYNTHETIC ONLY", uf2Sha256="a"*64, nativeElfSHA256="b"*64,
                                           buildManifestSHA256="c"*64, descriptorSHA256="d"*64),
                            profile=dict(a.PROFILE), generation=dict(a.PROFILE,bus=3,address=65),
                            refs=dict(buildLoad="offline only", linkedResetProof="offline only",
                                      oracle="T023-oracle.json", loadLifecycleControl=None,
                                      hostEvents=None, hostCoverage=None)), SPEC)


def model(p, n, mutate=None):
    """Synthesize the peer's bytes from the frozen model; never a target witness."""
    cfg = dict(zip(SPEC["snapshotColumns"], SPEC["snapshots"][n]))
    w = dict.fromkeys(SPEC["headerLE32"], 0)
    w["magic4"] = int.from_bytes(b"R2S1","little")
    w["challenge"] = int(p["tags"][n], 16)
    kv = int(p["K"], 16) if n else 0
    w["tokenLo"], w["tokenHi"] = kv & 0xffffffff, kv >> 32
    w["uptimeUsLo"] = (1_000_000 + n*1000) if n <= 3 else (2_200_000 + n*1000)
    w["armG"], w["liveG"] = (G if n else 0), (G if n < 4 else G+1)
    w["intent"] = w["rev"] = w["enable"] = 1
    for x,y in (("musicRX","rx"),("musicTX","tx"),("wireRouterCalls","wireRouterCalls"),
                ("nrow","nrow"),("phase","phase"),("xMask","xMask"),("staged","staged"),
                ("cancelled","cancelled"),("injected","injected")):
        w[x] = cfg[y]
    if n >= 4:
        w.update(savedUsLo=1_003_400, replayUsLo=1_003_400, offUsLo=1_003_500, onUsLo=2_103_500,
                 resetQueued=1, resetApplied=1, mounts=1, appliedAtMount=1,
                 onOrder=1, lastQueueOrder=2, lastApplyOrder=3, mountOrder=4, admitOrder=5)
    rows = [[{"g":G, "g+1":G+1}.get(x,x) for x in row] for row in SPEC["rows6LE32"][:cfg["nrow"]]]
    if mutate:
        mutate(w, rows)
    return struct.pack("<41I", *(w[k] for k in SPEC["headerLE32"])) + b"".join(struct.pack("<6I", *r) for r in rows)


class SyntheticMonitor:
    events = ()
    def drain(self):
        pass
    def end_capture(self):
        pass
    def report(self):
        return dict(events=[], errors=[], synthetic=True)


class SyntheticBackend(a.NativeBackend):
    def __init__(self, receipt, test, same_address, scenario):
        self.r = receipt
        self.monitor = SyntheticMonitor()
        self.next_id, self.cut_at, self.same_address, self.scenario = 1, None, same_address, scenario
        self.s = {}
        for epoch in (1,2):
            for role in ("midi","cdc"):
                host, peer = socket.socketpair()
                host.setblocking(False)
                test.addCleanup(host.close)
                test.addCleanup(peer.close)
                self.s[epoch,role] = host, peer
        self.h = self
        self.zero = {"path":"3-2","synthetic":True}
        self.r["probeBefore"] = self.zero

    def open_stream(self,b):
        epoch, role = b["synthetic"]
        return os.dup(self.s[epoch,role][0].fileno())

    def raw_acm(self, fd):
        pass

    def virtual_sysfs(self):
        t = a.us()
        if self.cut_at is None or t < self.cut_at+10_000:
            state, epoch = "present", 1
        elif t < self.cut_at + 1_060_000 and self.scenario != "no-observed-departure":
            return dict(state="absent")
        else:
            state, epoch = "present", 2
        p = a.PROFILE
        return dict(state=state, devPath="/synthetic/3-1", inode=880+epoch, busnum="3",
                    devnum=str(65 if self.same_address or epoch == 1 else 66), idVendor=p["vid"],
                    idProduct=p["pid"], serial=p["serial"], product=p["product"], bConfigurationValue="1")

    def snapshot(self,generation):
        current = self.virtual_sysfs()
        a.check_local(current,generation)
        e = current["inode"] - 880
        binds = {role: dict(node=f"/synthetic/{role}", ancestor=f"/synthetic/{e}/{role}",
                            synthetic=(e,role)) for role in ("midi","cdc")}
        return dict(usb=generation, localParent=current, bindings=binds,
                    descriptorHex="synthetic", strings={"0":"Diagnostics","2":"Music"})

    def guard(self, session, observe_events=True):
        a.check_local(self.virtual_sysfs(),session["generation"])
        a.require(self.virtual_sysfs()["inode"] == session["localParent"]["inode"],"synthetic parent changed")

    def end(self, refs):
        self.r["probeAfter"] = self.zero
        return super().end(refs)


def read_exact(sock, n):
    buf = bytearray()
    while len(buf) < n:
        if not select.select([sock], [], [], 3)[0]:
            raise TimeoutError("synthetic peer failed to receive host output")
        b = os.read(sock.fileno(), n-len(buf))
        if not b:
            raise EOFError("synthetic peer EOF")
        buf.extend(b)
    return bytes(buf)


def emit_chunks(sock, data):
    if len(data) < 20:
        os.write(sock.fileno(), data)
        return
    prev = 0
    for end in (2, 17, 162, 166, 251, len(data)):
        end = min(end, len(data))
        if end > prev:
            os.write(sock.fileno(), data[prev:end])
            prev = end
            time.sleep(.002)


def virtual_device(p, b, error, scenario):
    """Separate modeled peer, fixed step text and exact expected outgoing bytes."""
    e = 1
    try:
        for step in SPEC["steps"]:
            if step.startswith("quiet"):
                continue
            if step == "host REMOVE/ADD + fresh opens; no MCU reset, no ARM":
                e = 2
                continue
            if step.startswith("READ"):
                n = int(step[6])
                peer = b.s[e,"cdc"][1]
                raw = f"R {p['tags'][n]}\n".encode()
                if read_exact(peer,len(raw)) != raw:
                    raise ValueError(f"peer observed wrong J{n} request")
                frame = model(p,n)
                if scenario == "truncated" and n == 0:
                    emit_chunks(peer,frame[:-6])
                    return
                emit_chunks(peer,frame)
            elif step == "ARM K":
                peer = b.s[e,"cdc"][1]
                raw = f"A {p['K']}\n".encode()
                if read_exact(peer,len(raw)) != raw:
                    raise ValueError("peer observed wrong ARM request")
                emit_chunks(peer,f"K {p['K']}\n".encode())
            else:
                tokens=step.split()
                tx = bytes.fromhex(tokens[2])
                peer = b.s[e,"midi"][1]
                if read_exact(peer,len(tx)) != tx:
                    raise ValueError(f"peer observed wrong MIDI TX {step}")
                if tx == b"\x9f\x32\x13":
                    if scenario == "extra_old":
                        os.write(peer.fileno(), b"\x90\x39\x13")
                    b.cut_at = a.us()
                    # Shut down only our synthetic peer fds after a modeled departure.
                    time.sleep(.012)
                    b.s[1,"midi"][1].close(); b.s[1,"cdc"][1].close()
                    if scenario in ("extra_old","no-observed-departure"):
                        return
                elif len(tokens) > 3:
                    emit_chunks(peer,bytes.fromhex(tokens[-1]))
    except Exception as e:
        error.append(str(e))


class Offline(unittest.TestCase):
    def run_case(self, scenario="positive", same_address=True):
        p = plan()
        if scenario != "positive":
            p["bounds"] = dict(p["bounds"], quietUs=1000, responseUs=100000)
        r = a.empty_receipt()
        b = SyntheticBackend(r,self,same_address,scenario)
        errors = []
        t = threading.Thread(target=virtual_device,args=(p,b,errors,scenario),daemon=True)
        t.start()
        with patch.object(a,"active_sysfs",b.virtual_sysfs), patch.object(a,"zero_probe",lambda:b.zero):
            a.execute(p,SPEC,b,r)
        t.join(3.2)
        self.assertFalse(t.is_alive())
        self.assertEqual(errors,[])
        return p,r

    def test_fragmented_golden_cut_and_reopen_address_reuse(self):
        p,r = self.run_case()
        self.assertTrue(r["completeTrafficLocal"],r["errors"])
        self.assertEqual(r["residual"],[])
        self.assertEqual(len(r["frames"]),26)
        self.assertEqual(r["snapshotsDecoded"][-1]["header"]["nrow"],23)
        self.assertEqual(len(r["snapshotsDecoded"]),7)
        self.assertGreater(len(r["io"]), len(r["frames"]))
        for f in r["frames"]:
            chunks = f["segments"]
            extracted=""
            for x in chunks:
                row=r["io"][x["ioIndex"]]
                self.assertEqual((row["epoch"],row["openId"]), (f["epoch"],f["openId"]))
                b=row.get("actualHex",row["hex"])
                extracted+=b[x["offset"]*2:(x["offset"]+x["bytes"])*2]
            self.assertEqual(extracted, f["hex"])
        old,new = r["epochs"]
        self.assertEqual(old["generation"]["address"],new["generation"]["address"])
        self.assertNotEqual(old["before"]["localParent"]["inode"],new["before"]["localParent"]["inode"])
        self.assertTrue(any(x["state"]=="absent" for x in r["cut"]["localSamples"]))
        for k in ("midi", "cdc"):
            self.assertNotEqual(old["handles"][k]["openId"],new["handles"][k]["openId"])
            self.assertLess(old["handles"][k]["closeUs"], new["handles"][k]["openUs"])
        self.assertEqual([x["stage"] for x in r["quietWindows"]], ["initial","J5-to-J6","tail"])
        for x in r["quietWindows"]:
            self.assertGreaterEqual(x["endUs"]-x["startUs"],x["requiredUs"])
        self.assertEqual(r["lifecycle"]["qualification"], "unqualified")
        self.assertIn("T020",r["lifecycle"]["errors"][0])
        if os.environ.get("T026_SYNTHETIC_EXPORT"):
            Path(os.environ["T026_SYNTHETIC_EXPORT"]).write_text(
                json.dumps(dict(kind="plan", plan=p, offlineOnly=True))+"\n"+
                json.dumps(dict(r, offlineOnly=True))+"\n")

    def test_truncated_binary_stops_before_arm(self):
        _,r = self.run_case("truncated")
        self.assertFalse(r["completeTrafficLocal"])
        self.assertIn("partial bytes",r["errors"][0])
        self.assertEqual(len(r["frames"]),1)
        self.assertEqual(r["frames"][0]["stage"],"J0")
        self.assertTrue(r["residual"])

    def test_old_unsolicited_bytes_after_marker_stop(self):
        _,r = self.run_case("extra_old")
        self.assertFalse(r["completeTrafficLocal"])
        self.assertIn("unexpected data on old handle",r["errors"][0])
        self.assertEqual(len(r["epochs"]),1)
        self.assertTrue(r["residual"])

    def test_readdress_without_old_departure_does_not_open(self):
        _,r = self.run_case("no-observed-departure",same_address=False)
        self.assertFalse(r["completeTrafficLocal"])
        self.assertRegex(r["errors"][0], "identity changed|without observed old departure")
        self.assertEqual(len(r["epochs"]),1)
        self.assertFalse(any(f["epoch"] == 2 for f in r["frames"]))

    def test_short_write_and_independent_feed_refs(self):
        r = a.empty_receipt()
        sess = dict(epoch=1, fds=dict(midi=101,cdc=102), handles={
            "midi":{"openId":1}, "cdc":{"openId":2}})
        class Guards:
            def guard(self, session):
                pass
        t = a.Transport(sess,r,Guards())
        with patch.object(a.os,"write",return_value=2) as w:
            with self.assertRaisesRegex(ValueError,"short write"):
                t.send("midi","first-MIDI",bytes.fromhex("903c51"))
            w.assert_called_once()
        self.assertEqual(r["io"][0]["actualHex"],"903c")
        self.assertEqual(r["frames"][0]["transferred"],2)
        p = plan()
        p["refs"]["hostEvents"] = "only-events-no-control"
        with self.assertRaisesRegex(ValueError,"partial host"):
            a.make_plan(p,SPEC)

    def test_wrong_local_witness_or_identity_rejected(self):
        for label,n,mutate in [
            ("nonce",1,lambda h,r:h.update(challenge=h["challenge"]^1)),
            ("token",4,lambda h,r:h.update(tokenHi=0,tokenLo=0)),
            ("generation",4,lambda h,r:h.update(liveG=G)),
            ("stale",4,lambda h,r:h.update(staleSinkCalls=1)),
            ("prefix",3,lambda h,r:r[2].__setitem__(5,0)),
            ("stage",4,lambda h,r:h.update(staged=0)),
            ("B early",4,lambda h,r:h.update(xMask=0)),
            ("late sticky fault",6,lambda h,r:h.update(fault=1)),
            ("mount before reset",4,lambda h,r:h.update(mountOrder=2)),
            ("off duration",4,lambda h,r:h.update(offUsLo=h["onUsLo"]-123)),
        ]:
            with self.subTest(label=label):
                p=plan()
                v=a.OracleGuard(SPEC,p)
                for i in range(n):
                    v.accept(i,model(p,i),i)
                with self.assertRaises(ValueError):
                    v.accept(n,model(p,n,mutate),n)

    def test_framing_and_pinned_profile(self):
        p=plan()
        raw=model(p,6)
        self.assertIsNone(a.frame_length(raw[:100],"R2S1"))
        self.assertEqual(a.frame_length(raw[:164],"R2S1"),716)
        with self.assertRaisesRegex(ValueError,"malformed ARM"):
            a.frame_length(b"N 02\n",19)
        with self.assertRaisesRegex(ValueError,"magic"):
            a.frame_length(b"S1S1","R2S1")
        with self.assertRaisesRegex(ValueError,"nrow"):
            a.frame_length(raw[:160]+(33).to_bytes(4,"little"),"R2S1")
        with self.assertRaisesRegex(ValueError,"boundary"):
            a.decode_snapshot(raw+b"x",SPEC)
        p["profile"]["product"]="MiniMIDI V2 Slice 1 YD v1"
        with self.assertRaisesRegex(ValueError,"not the T023"):
            a.make_plan(p,SPEC)
        with self.assertRaisesRegex(ValueError,"wrong SHA"):
            a.inputs(__file__,root/"T023-oracle.json")


if __name__ == "__main__":
    unittest.main(verbosity=2)
