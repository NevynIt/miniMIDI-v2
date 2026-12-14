#!/usr/bin/env python3
"""T133 -- host-side reset/reopen scenario for usb_host (SIMULATION).

Local verification artifact inside firmware/modules/usb_host. Distinct from
Runtime T132 (Router/Boot route state across reset): the modeled subject
here is usb_host owned state -- configured identity, generations, handle
close/retire, queue delivery rules -- exercised through a reset/reopen of
the Boot1 candidate.

Scenario phases
  1 baseline   configure strict identity; open old instance; capture
               identity; CDC challenge with precommitted nonce[0].
  2 held-on    send one transformed On 903c51 -> 904851, consume it with
               explicit old-session receive accounting, and leave it held.
  3 close      close old MIDI+CDC handles; retire the generation; drain
               any old-session queue remainder into the accounting; the
               old instance's late detach-flush Off (804851, modeled: held
               key 0x48 at held velocity 0x51 -- the frozen receipts do
               not capture detach, T112 lifecycleQualified=False) must be
               discarded as a retired-generation frame, never delivered.
  4 reset      model a fresh instance: same strict identity, fresh held
               note state, its own nonzero CDC generation value (arbitrary;
               no relationship to the old session's generation is required
               or asserted -- see Generation semantics).
  5 reopen     reopen under strict identity match (all seven fields);
               CDC challenge with precommitted nonce[1]; require no
               unsolicited frames on reopened-session ingress (old-session
               frames were drained and accounted for at close), then
               same-channel/key On transformed +12 (903c51 -> 904851)
               followed by matched Off (803c29 -> 804829), held state
               released, and end-of-session accounting showing exactly
               the two transformed frames with the queue drained empty.

Traffic primitives are reused from the frozen T007/T112 contract, not
invented here:
  * profile tuple and precommitted nonces: hardware_testing/
    T112-traffic-native/plan.json (frozen plan line)
  * Q/S wire format and STATUS validation: hardware_testing/t007-acquire.py,
    recorded SHA-256 05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9
    (unchanged T007 per T112-result.md); the STATUS regex and the field
    checks (nonce echo, nonzero generation, I=R=E=1, X=T=completed, F=0)
    are copied from the frozen collector
  * MIDI pairs 903c51->904851 and 803c29->804829: frozen
    firmware/contracts/slice1_smoke.tsv and the T112 native capture
    hardware_testing/T112-traffic-native/capture.jsonl, SHA-256
    8450c55c0bbf484f983e2ebd6c78ac6d86dfe6de97914ed3b710bad530af2e80
    (per testing/T112-traffic-independent.md; the T112-result.md record of
    this digest is truncated -- corrected per testing review #2067)
  * held-instance capture context: hardware_testing/t112-held-traffic.py,
    recorded SHA-256 26714215fb2da3343c239207c0fa10d77bf7649af6b46fc73880973257789ab4
    (unmodified)
  * Q = 11 bytes  b"Q <NONCE>\n"
    S = 67 bytes  b"S <NONCE> <G:08X> <I:08X> <R:08X> <E> <X:08X> <T:08X> <F:08X>\n"
    with I=R=E=1, F=0, X=T=completed MIDI messages in this instance's
    session, G nonzero and constant within one session.

Generation semantics (corrected per testing review #2133): the frozen
contract requires the CDC generation G to be nonzero and constant only
within one open session. T006/T007 make no cross-boot claim, and T134
characterizes a reset-to-1 aliasing in which G restarts. This scenario
therefore asserts no relationship between the two sessions' generations
-- not inequality, not ordering, not equality. Frame delivery is gated by
handle lifetime (a closed handle's instance cannot deliver into the
reopened session), never by generation value, so a fresh instance whose G
restarts at the old value would behave identically. The two modeled
generation values are arbitrary choices.

SIMULATION LABEL: everything is an in-process model. No USB bus, sysfs,
device nodes, uevents, physical reset, re-enumeration, or lifecycle. The
device instance, handles, reset, and note state are simulated objects.
The modeled reset proves host-side ordering and oracle behavior only; it
makes no physical lifecycle claim (T020/T112 scope unchanged). Modeled
CDC generation values are arbitrary; the real G of a reset device is
unknown until bench observation, and no cross-reset relation between the
sessions' generations is asserted (see Generation semantics). The
detach-flush and resync-flush frames are modeled (held key at held
velocity); no frozen receipt captures them. The unsolicited-frame oracle
is MIDI-only: CDC challenge replies are validated as direct return bytes;
no CDC receive queue is modeled across close/reopen (testing scope note
#2110).

Revisions
  v1  initial delivery (usb_host seat).
  v2  testing review #2067: explicit old-session receive accounting
      (consumed/drain), close-time drain, no-unsolicited-frames limited to
      reopened-session ingress; corrected truncated capture SHA.
  v3  builder execution #2106 (Python 3.13.16, source SHA-256
      27e3bd24a6d727cdcc2e649e1dcbad61f16f93993844670bc8c1434bfc7383a3):
      held-note-state-leak was inert -- the modeled run returned
      pass=true, so the negative control never reached its named check.
      v3 models the fault explicitly: the fresh instance inherits the old
      session's held-note state and its device-side resync flushes it as
      an unsolicited Off, so the control fails uniquely at
      no-unsolicited-frames. Full-file rewrite; the frozen T007 STATUS
      regex and field checks are copied from the collector.
  v3.1  testing scope note #2110: stated that the unsolicited-frame
      oracle is MIDI-only (CDC replies are direct return bytes; no CDC
      receive queue is modeled across close/reopen). No behavior change.
      Builder execution #2130 (Python 3.13.16, source SHA-256
      763ab90f118181f5dc9f9190c04afbd44a973c6041672ddb57f4d83758528dea):
      all five invocations exit 0 -- happy 11 checks pass, and each fault
      is caught at its named check.
  v3.2  testing review #2133 / PM: removed the invalid cross-boot
      generation inequality (the old `gen_b == gen_a` raise) and every
      "generations differ across reset" narrative. The contract requires
      a nonzero, constant generation only within each session, and T134
      characterizes a reset-to-1 restart; the scenario now asserts no
      cross-reset relation (see Generation semantics) and gates delivery
      by handle lifetime, never by generation value. Within-session
      nonzero/constant generation and status-field checks are retained.
      No other behavior change. Builder rerun and Testing review pending.

Usage (Python 3.8+, stdlib only, deterministic output, no timestamps):
  python3 t133-reset-reopen-scenario.py                # happy path
  python3 t133-reset-reopen-scenario.py --fault stale-frame-leak
  python3 t133-reset-reopen-scenario.py --fault held-note-state-leak
  python3 t133-reset-reopen-scenario.py --fault identity-drift
  python3 t133-reset-reopen-scenario.py --selfcheck

Exit codes
  happy path : 0 if the scenario passes, 1 if it fails.
  --fault    : 0 only if the scenario fails at the fault's named check
               (negative control satisfied); 1 if the fault was not caught
               or was caught elsewhere. The JSONL result line reports the
               scenario's own pass=false for a caught fault.
  --selfcheck: 0 only if the happy run passes all 11 checks and every
               fault is caught at its named check; 1 otherwise.
  any        : 2 on harness error (bad arguments or an unexpected
               exception), reported as a {"kind":"stop"} line.
"""

import json
import re
import sys

SIMULATION = True

# Frozen plan profile (hardware_testing/T112-traffic-native/plan.json);
# the seven identity fields follow the T007 PROFILE tuple order.
PROFILE = {
    "path": "3-1",
    "vid": "cafe",
    "pid": "4009",
    "serial": "5044187858B16B0C",
    "product": "MiniMIDI V2 Boot1 YD b1v1",
    "bcdDevice": "0501",
    "config": 1,
}
IDENTITY_FIELDS = ("path", "vid", "pid", "serial", "product",
                   "bcdDevice", "config")

# Precommitted nonces, frozen plan line; the old session uses nonce[0],
# the reopened session nonce[1].
NONCES = ("49007FAF", "35438B0B", "FD90F68F", "05AFF249", "DF122E58")

# Frozen MIDI pairs (slice1_smoke.tsv steps 1 and 3; T007 STEPS 1-2).
ON_HELD = bytes.fromhex("903c51")          # On, channel 0, note 0x3c, vel 0x51
ON_HELD_REPLY = bytes.fromhex("904851")    # +12 transform, same channel/key
OFF_MATCH = bytes.fromhex("803c29")        # Off, channel 0, note 0x3c, vel 0x29
OFF_MATCH_REPLY = bytes.fromhex("804829")  # +12 transform; matches held note
HELD_STATE = {0x48: 0x51}                  # held transformed note -> velocity
FLUSH_FRAME = bytes.fromhex("804851")      # modeled flush: held key 0x48 at held velocity 0x51

# Modeled CDC generations. GEN_OLD matches the frozen capture's observed
# G (slice1_smoke.tsv step 0: 00000001). GEN_NEW is an arbitrary choice;
# no cross-reset relation is asserted or required (testing #2133).
GEN_OLD = 0x00000001
GEN_NEW = 0x0000A7F3

DRIFTED_SERIAL = "5044187858B16B0D"        # one character off the frozen serial

Q_LEN = 11
STATUS_LEN = 67
# STATUS regex copied verbatim from the frozen T007 collector.
STATUS = re.compile(rb"S ([0-9A-F]{8}) ([0-9A-F]{8}) ([0-9A-F]{8}) "
                    rb"([0-9A-F]{8}) ([01]) ([0-9A-F]{8}) ([0-9A-F]{8}) ([0-9A-F]{8})\n")

FAULTS = ("stale-frame-leak", "held-note-state-leak", "identity-drift")
EXPECTED_FAIL_CHECK = {
    "stale-frame-leak": "retired-frame-discarded",
    "held-note-state-leak": "no-unsolicited-frames",
    "identity-drift": "reopen-identity-strict",
}

LIMITS = [
    "In-process simulation only: no USB bus, sysfs, device nodes, uevents, "
    "physical reset, re-enumeration, or lifecycle evidence; T020/T112 scope "
    "is unchanged.",
    "Device behavior is modeled after the frozen T007/T112 receipts and is "
    "not observed beyond them; the detach-flush and resync-flush frames are "
    "modeled (held key at held velocity) and no frozen receipt captures them.",
    "The unsolicited-frame oracle is MIDI-only: CDC challenge replies are "
    "validated as direct return bytes; no CDC receive queue is modeled across "
    "close/reopen (testing scope note #2110).",
    "CDC generation values are arbitrary modeling choices. The contract "
    "requires a nonzero, constant generation only within one open session; "
    "no cross-reset relation is asserted, and a generation restarting at the "
    "old value (T134 reset-to-1 aliasing) would be accepted.",
    "Not a substitute for Runtime T132 (Router/Boot route state across "
    "reset) or for any bench reconnect experiment.",
]

PROVENANCE = [
    {"artifact": "hardware_testing/t007-acquire.py",
     "role": "Q/S wire format and STATUS validation semantics, copied verbatim",
     "sha256": "05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9",
     "note": "unchanged T007 per T112-result.md; SHA recorded from team "
             "receipts, not recomputed in this seat"},
    {"artifact": "hardware_testing/T112-traffic-native/plan.json",
     "role": "profile tuple and precommitted nonces",
     "sha256": None, "note": "frozen plan line"},
    {"artifact": "hardware_testing/T112-traffic-native/capture.jsonl",
     "role": "observed traffic context for the reused MIDI pairs",
     "sha256": "8450c55c0bbf484f983e2ebd6c78ac6d86dfe6de97914ed3b710bad530af2e80",
     "note": "per testing/T112-traffic-independent.md; the T112-result.md "
             "record of this digest is truncated -- corrected per testing "
             "review #2067"},
    {"artifact": "hardware_testing/t112-held-traffic.py",
     "role": "held-instance capture context",
     "sha256": "26714215fb2da3343c239207c0fa10d77bf7649af6b46fc73880973257789ab4",
     "note": "unmodified"},
    {"artifact": "firmware/contracts/slice1_smoke.tsv",
     "role": "MIDI pairs 903c51->904851 and 803c29->804829; S-frame field "
             "layout with X=T=completed count and observed G=00000001",
     "sha256": None, "note": "frozen contract slice"},
]


class ScenarioError(Exception):
    """A named check failed; the scenario reports it and stops."""

    def __init__(self, check, detail):
        super().__init__(detail)
        self.check = check
        self.detail = detail


class DeviceInstance:
    """One modeled boot of the firmware: strict identity, a per-boot CDC
    generation, held-note state, and the completed-message count. The
    generation is a per-boot counter; nothing here relates it to any other
    boot's generation (testing #2133)."""

    def __init__(self, gen, held=None, serial=None):
        if not gen:
            raise ValueError("generation must be nonzero")
        self.gen = gen
        self.identity = dict(PROFILE)
        if serial is not None:
            self.identity["serial"] = serial
        self.held = dict(held) if held else {}
        self.completed = 0

    def challenge(self, nonce):
        """Answer Q with this instance's 67-byte S status frame."""
        return (b"S %s %08X %08X %08X 1 %08X %08X %08X\n"
                % (nonce.encode("ascii"), self.gen, 1, 1,
                   self.completed, self.completed, 0))

    def receive_midi(self, frame):
        """Device side: transpose +12 semitones on the same channel, track
        held notes, count the message, and answer with the transformed
        frame (frozen pairs: 903c51->904851, 803c29->804829)."""
        status, note, vel = frame[0], frame[1], frame[2]
        command, channel = status & 0xF0, status & 0x0F
        out_note = note + 12
        if command == 0x90:
            if vel == 0:
                raise ValueError(
                    "On-with-zero-velocity is outside the frozen pairs")
            self.held[out_note] = vel
            reply = bytes((0x90 | channel, out_note, vel))
        elif command == 0x80:
            self.held.pop(out_note, None)
            reply = bytes((0x80 | channel, out_note, vel))
        else:
            raise ValueError("unsupported command in scenario: 0x%02x"
                             % command)
        self.completed += 1
        return reply

    def detach_flush(self):
        """Modeled detach/resync behavior: flush every held note as an Off
        at its held velocity, then release. No frozen receipt captures
        detach (T112 lifecycleQualified=False), so these frames are
        modeled, not observed."""
        frames = [bytes((0x80, note, vel))
                  for note, vel in sorted(self.held.items())]
        self.held = {}
        return frames


class Handle:
    """An open MIDI+CDC handle pair bound to one device instance.
    closed: the close was logged. bound: frames from the instance are
    still deliverable to this handle (deactivation not done)."""

    def __init__(self, session, instance):
        self.session = session
        self.instance = instance
        self.closed = False
        self.bound = True

    def close(self, deactivate=True):
        self.closed = True
        if deactivate:
            self.bound = False


class HostModel:
    """usb_host owned state: the open handle pair, session tags, the MIDI
    receive queue, and receive accounting (consumed / discarded). Frame
    delivery is gated by handle lifetime -- a frame is deliverable only
    from the instance bound to the open handle that was not deactivated at
    close. Generation values never gate delivery (testing #2133): a closed
    handle's instance cannot deliver into the reopened session regardless
    of what G values the two boots carry."""

    def __init__(self):
        self.handle = None
        self.midi_rx = []       # FIFO of (session, gen, frame)
        self.consumed = []      # {session, hex, gen} -- frames the host consumed
        self.discarded = []     # {hex, gen, reason} -- frames never delivered
        self.session_gen = {}   # session tag -> generation seen in that session

    def open_handles(self, session, instance):
        self.handle = Handle(session, instance)
        # Device-side resync on open: held note state on the instance is
        # flushed as Off frames (modeled). A fresh instance holds nothing;
        # the held-note-state-leak control inherits held state.
        for frame in instance.detach_flush():
            self.ingress_midi(frame, instance)

    def close_handles(self, deactivate=True):
        if self.handle is not None:
            self.handle.close(deactivate)
            if deactivate:
                self.handle = None    # unbind; the session is retired

    def ingress_midi(self, frame, source):
        """Deliver a device frame iff the open handle is still bound to the
        source instance; otherwise record it as discarded. Returns whether
        it was delivered."""
        if (self.handle is not None and self.handle.bound
                and self.handle.instance is source):
            self.midi_rx.append((self.handle.session, source.gen, frame))
            return True
        self.discarded.append({"hex": frame.hex(), "gen": source.gen,
                               "reason": "retired-instance"})
        return False

    def send_midi(self, frame):
        """Host writes on the open handle; the bound instance answers; the
        transformed reply is queued for this session."""
        if self.handle is None:
            raise RuntimeError("send_midi with no open handle")
        reply = self.handle.instance.receive_midi(frame)
        self.midi_rx.append((self.handle.session, self.handle.instance.gen,
                             reply))

    def drain_midi(self, session):
        """Pop this session's pending frames into explicit receive
        accounting; returns [(gen, frame)]."""
        out = [(g, f) for (s, g, f) in self.midi_rx if s == session]
        self.midi_rx = [e for e in self.midi_rx if e[0] != session]
        for g, f in out:
            self.consumed.append({"session": session, "hex": f.hex(), "gen": g})
        return out

    def pending(self):
        return [[s, g, f.hex()] for (s, g, f) in self.midi_rx]


def strict_identity(inst, check):
    """Strict seven-field identity match against the frozen plan profile."""
    for field in IDENTITY_FIELDS:
        if inst.identity[field] != PROFILE[field]:
            raise ScenarioError(
                check,
                "identity field %s: expected %r, got %r"
                % (field, PROFILE[field], inst.identity[field]))


def validate_status(host, data, nonce, completed_expected, session, check):
    """Frozen T007 STATUS semantics: 67 bytes, fullmatch against the frozen
    regex, nonce echo, nonzero generation constant within the session,
    I=R=E=1, X=T=completed message count, F=0. Returns the generation.
    No comparison is made against any other session's generation."""
    if len(data) != STATUS_LEN:
        raise ScenarioError(check, "S frame is %d bytes, expected %d"
                            % (len(data), STATUS_LEN))
    m = STATUS.fullmatch(data)
    if m is None:
        raise ScenarioError(check,
                            "S frame does not match the frozen T007 STATUS regex")
    h, g, i, r, e, x, tx, f = m.groups()
    parsed = [int(y, 16) for y in (g, i, r, e, x, tx, f)]
    gen = parsed[0]
    if h != nonce.encode("ascii"):
        raise ScenarioError(check, "nonce echo mismatch: %r != %r"
                            % (h, nonce))
    if not gen:
        raise ScenarioError(check, "generation must be nonzero")
    if parsed[1:4] != [1, 1, 1]:
        raise ScenarioError(check, "I/R/E must all be 1: %r" % (parsed[1:4],))
    if parsed[4] != parsed[5] or parsed[4] != completed_expected:
        raise ScenarioError(check, "X/T must equal the completed message count "
                                   "%d: %r" % (completed_expected, parsed[4:6]))
    if parsed[6] != 0:
        raise ScenarioError(check, "F must be 0, got %d" % (parsed[6],))
    prev = host.session_gen.get(session)
    if prev is None:
        host.session_gen[session] = gen
    elif prev != gen:
        raise ScenarioError(check,
                            "generation changed within session %s: %d -> %d"
                            % (session, prev, gen))
    return gen


def run(fault=None):
    rows = []
    passed = False
    failure = None

    def emit(kind, **fields):
        rows.append({"kind": kind, **fields})

    try:
        # Phase 1: baseline identity and CDC challenge on the old instance.
        inst_a = DeviceInstance(GEN_OLD)
        host = HostModel()
        host.open_handles("old-session", inst_a)
        emit("session-open", session="old-session", gen=inst_a.gen)
        strict_identity(inst_a, "baseline-identity-strict")
        emit("check", name="baseline-identity-strict", ok=True,
             detail="all seven identity fields match the frozen plan profile "
                    "on strict match")

        nonce0 = NONCES[0]
        q = b"Q %s\n" % nonce0.encode("ascii")
        emit("cdc-tx", hex=q.hex(), length=len(q), nonce=nonce0)
        status = inst_a.challenge(nonce0)
        emit("cdc-rx", hex=status.hex(), length=len(status))
        gen_a = validate_status(host, status, nonce0, inst_a.completed,
                                "old-session", "cdc-challenge-old")
        emit("check", name="cdc-challenge-old", ok=True,
             detail="Q 11 bytes with precommitted nonce[0]; S 67 bytes; G nonzero "
                    "and constant within the old session; I=R=E=1; X=T=%d; F=0"
                    % inst_a.completed)

        # Phase 2: one transformed On, explicitly accounted for, left held.
        host.send_midi(ON_HELD)
        emit("midi-tx", hex=ON_HELD.hex())
        drained = host.drain_midi("old-session")
        if len(drained) != 1 or drained[0] != (gen_a, ON_HELD_REPLY):
            raise ScenarioError(
                "held-on-transformed",
                "expected exactly [(gen %d, %s)], got %r"
                % (gen_a, ON_HELD_REPLY.hex(),
                   [[g, f.hex()] for g, f in drained]))
        if inst_a.held != HELD_STATE:
            raise ScenarioError(
                "held-on-transformed",
                "transformed On did not leave the note held: %r" % (inst_a.held,))
        emit("midi-rx", hex=ON_HELD_REPLY.hex(), consumed="old-session")
        emit("check", name="held-on-transformed", ok=True,
             detail="same channel/key as the frozen pair; +12 transform; "
                    "velocity preserved; reply consumed with explicit "
                    "old-session receive accounting; note left held")

        # Phase 3: close the old handles, retire the session, drain the
        # remainder, and the old instance's late detach-flush must be
        # discarded, never delivered.
        stale = fault == "stale-frame-leak"
        host.close_handles(deactivate=not stale)
        if stale:
            emit("fault-injected", fault=fault,
                 effect="close skipped handle deactivation; the retired "
                        "instance remains bound and keeps delivering")
        emit("session-close", session="old-session", deactivated=not stale)
        if host.handle is not None and not host.handle.closed:
            raise ScenarioError("old-handles-closed",
                                "old handle still open after close")
        emit("check", name="old-handles-closed", ok=True,
             detail="old MIDI+CDC handles closed; old-session tagged closed")
        remainder = host.drain_midi("old-session")
        emit("drain", session="old-session",
             frames=[[g, f.hex()] for g, f in remainder])
        for frame in inst_a.detach_flush():
            delivered = host.ingress_midi(frame, inst_a)
            emit("device-tx", hex=frame.hex(), gen=inst_a.gen,
                 delivered=delivered, source="old-instance-detach-flush")
        if host.midi_rx:
            raise ScenarioError(
                "retired-frame-discarded",
                "late detach-flush was delivered instead of discarded: "
                "queue=%r" % (host.pending(),))
        if not any(d["hex"] == FLUSH_FRAME.hex()
                   and d["reason"] == "retired-instance"
                   for d in host.discarded):
            raise ScenarioError(
                "retired-frame-discarded",
                "late detach-flush was not recorded as discarded: %r"
                % (host.discarded,))
        emit("check", name="retired-frame-discarded", ok=True,
             detail="late detach-flush Off %s (gen %d; modeled held key 0x48 "
                    "at held velocity 0x51) discarded as retired-instance; "
                    "never delivered" % (FLUSH_FRAME.hex(), GEN_OLD))

        # Phase 4: model a fresh instance after the reset. Same strict
        # identity; fresh held-note state; its own nonzero generation value.
        # The value is arbitrary -- no relation to the old session's
        # generation is required or asserted (testing #2133).
        inst_b = DeviceInstance(
            GEN_NEW,
            held=dict(HELD_STATE) if fault == "held-note-state-leak" else {},
            serial=DRIFTED_SERIAL if fault == "identity-drift" else None)
        if fault == "held-note-state-leak":
            emit("fault-injected", fault=fault,
                 effect="fresh instance inherits the old session's held-note "
                        "state %r; device-side resync flushes it on reopen"
                        % (HELD_STATE,))
        if fault == "identity-drift":
            emit("fault-injected", fault=fault,
                 effect="fresh instance serial differs from the frozen "
                        "profile in one character: %s"
                        % (inst_b.identity["serial"],))
        emit("device-created", gen=inst_b.gen, held=dict(inst_b.held))

        # Phase 5: reopen under strict identity match.
        host.open_handles("reopened-session", inst_b)
        emit("session-open", session="reopened-session", gen=inst_b.gen)
        if host.midi_rx:
            emit("device-resync-flush",
                 frames=[[g, f.hex()] for (s, g, f) in host.midi_rx])
        strict_identity(inst_b, "reopen-identity-strict")
        emit("check", name="reopen-identity-strict", ok=True,
             detail="all seven identity fields match the frozen plan profile; "
                    "the reopened session is accepted")

        nonce1 = NONCES[1]
        q = b"Q %s\n" % nonce1.encode("ascii")
        emit("cdc-tx", hex=q.hex(), length=len(q), nonce=nonce1)
        status = inst_b.challenge(nonce1)
        emit("cdc-rx", hex=status.hex(), length=len(status))
        gen_b = validate_status(host, status, nonce1, inst_b.completed,
                                "reopened-session", "cdc-challenge-new")
        emit("check", name="cdc-challenge-new", ok=True,
             detail="Q 11 bytes with precommitted nonce[1]; S 67 bytes; G nonzero "
                    "and constant within the reopened session; I=R=E=1; X=T=%d; "
                    "F=0" % inst_b.completed)

        # Reopened-session ingress must be clean before the first write:
        # old-session frames were drained and accounted at close, and any
        # ingress since reopen would be unsolicited.
        if host.midi_rx:
            raise ScenarioError(
                "no-unsolicited-frames",
                "unexpected frames on reopened-session ingress before the "
                "first write: %r" % (host.pending(),))
        emit("check", name="no-unsolicited-frames", ok=True,
             detail="old-session frames were drained and accounted at close; "
                    "reopened-session ingress clean before first write")

        host.send_midi(ON_HELD)
        emit("midi-tx", hex=ON_HELD.hex())
        drained = host.drain_midi("reopened-session")
        if len(drained) != 1 or drained[0] != (gen_b, ON_HELD_REPLY):
            raise ScenarioError(
                "post-reset-on-transformed",
                "expected exactly [(gen %d, %s)], got %r"
                % (gen_b, ON_HELD_REPLY.hex(),
                   [[g, f.hex()] for g, f in drained]))
        emit("midi-rx", hex=ON_HELD_REPLY.hex(), consumed="reopened-session")
        emit("check", name="post-reset-on-transformed", ok=True,
             detail="same channel/key as the earlier held On; +12 transform; "
                    "velocity preserved")
        host.send_midi(OFF_MATCH)
        emit("midi-tx", hex=OFF_MATCH.hex())
        drained = host.drain_midi("reopened-session")
        if len(drained) != 1 or drained[0] != (gen_b, OFF_MATCH_REPLY):
            raise ScenarioError(
                "post-reset-off-matched",
                "expected exactly [(gen %d, %s)], got %r"
                % (gen_b, OFF_MATCH_REPLY.hex(),
                   [[g, f.hex()] for g, f in drained]))
        if inst_b.held != {}:
            raise ScenarioError(
                "post-reset-off-matched",
                "matched Off did not release held state: %r" % (inst_b.held,))
        emit("midi-rx", hex=OFF_MATCH_REPLY.hex(), consumed="reopened-session")
        emit("check", name="post-reset-off-matched", ok=True,
             detail="matched the transformed On; held state released")

        # End-of-session accounting: the reopened session delivered exactly
        # the transformed On and matched Off, and the queue is drained empty.
        pending = host.drain_midi("reopened-session")
        reopened = [c["hex"] for c in host.consumed
                    if c["session"] == "reopened-session"]
        if pending or reopened != [ON_HELD_REPLY.hex(), OFF_MATCH_REPLY.hex()]:
            raise ScenarioError(
                "final-drain-empty",
                "reopened-session accounting: pending=%r consumed=%r"
                % ([[g, f.hex()] for g, f in pending], reopened))
        emit("check", name="final-drain-empty", ok=True,
             midi_frames=reopened, discarded_total=len(host.discarded))
        passed = True
    except ScenarioError as err:
        failure = {"check": err.check, "detail": err.detail}
        emit("check", name=err.check, ok=False, detail=err.detail)
    checks_passed = len([r for r in rows
                         if r["kind"] == "check" and r.get("ok") is True])
    result = {
        "kind": "result",
        "simulation": SIMULATION,
        "pass": passed,
        "fault": fault,
        "failedCheck": failure["check"] if failure else None,
        "failure": failure,
        "checks_passed": checks_passed,
        "limits": LIMITS,
        "provenance": PROVENANCE,
    }
    for row in rows:
        print(json.dumps(row, separators=(",", ":")))
    print(json.dumps(result, separators=(",", ":")))
    return passed, failure


def main(argv):
    args = argv[1:]
    if args == []:
        passed, _failure = run()
        return 0 if passed else 1
    if len(args) == 2 and args[0] == "--fault" and args[1] in FAULTS:
        passed, failure = run(args[1])
        caught = (not passed) and failure is not None and \
            failure["check"] == EXPECTED_FAIL_CHECK[args[1]]
        print(json.dumps({"kind": "fault-verdict", "simulation": SIMULATION,
                          "fault": args[1], "caughtAtExpectedCheck": caught},
                         separators=(",", ":")))
        return 0 if caught else 1
    if args == ["--selfcheck"]:
        cases = [("happy", None, True, None)]
        cases += [(name, name, False, EXPECTED_FAIL_CHECK[name])
                  for name in ("stale-frame-leak",
                               "held-note-state-leak",
                               "identity-drift")]
        all_ok = True
        for label, fault, want_pass, want_check in cases:
            passed, failure = run(fault)
            got_check = failure["check"] if failure else None
            ok = (passed == want_pass) and (got_check == want_check)
            all_ok = all_ok and ok
            print(json.dumps({"kind": "selfcheck-case",
                              "simulation": SIMULATION, "case": label,
                              "pass": passed, "failedCheck": got_check,
                              "expectedPass": want_pass,
                              "expectedCheck": want_check, "ok": ok},
                             separators=(",", ":")))
        print(json.dumps({"kind": "selfcheck-result", "simulation": SIMULATION,
                          "pass": all_ok}, separators=(",", ":")))
        return 0 if all_ok else 1
    print(json.dumps({"kind": "usage", "simulation": SIMULATION,
                      "error": "unsupported arguments: %r" % (args,),
                      "options": ["--selfcheck"] +
                                 ["--fault %s" % n for n in FAULTS]},
                     separators=(",", ":")))
    return 2


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except Exception as err:  # harness error: not a scenario result
        print(json.dumps({"kind": "stop", "simulation": SIMULATION,
                          "error": "%s: %r" % (type(err).__name__, err),
                          "retry": False}, separators=(",", ":")))
        sys.exit(2)