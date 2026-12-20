"""Fixed terminal interactions. Never send audio, flash, storage or update commands."""

import json
import re
import time

from preflight import check, g, root

rows = []


def save(port, tx, rx=""):
    print(port, ">", tx, "<", rx, flush=True)
    rows.append([port, tx, rx])


def write(port, s):
    g.gate()
    payload = s.encode("ascii")
    check(port.write(payload) == len(payload), "short write")


def receive(port):
    g.gate()
    data = port.read_until(size=1100)
    check(data.endswith(b"\n"), f"incomplete response {data[:90]!r}")
    return data[:-1].decode("ascii")


class Console:
    def __init__(self, name, port):
        self.name = name
        self.port = port

    def ask(self, line, expect=None):
        write(self.port, line + "\n")
        reply = receive(self.port)
        save(self.name, line, reply)
        if expect is not None:
            check(reply == expect, f"{line!r} got {reply!r}, expected {expect!r}")
        return reply

    def partial(self, text):
        write(self.port, text)
        save(self.name, text + " [partial]")
        time.sleep(0.025)

    def status(self):
        write(self.port, ":status\n:pwd\n")
        txt = []
        for _ in range(12):
            line = receive(self.port)
            if line == "/":
                break
            txt.append(line)
        check(
            line == "/" and txt and txt[0].startswith("Lua "), f"native status {txt!r}"
        )
        save(self.name, ":status", "\n".join(txt))
        return "\n".join(txt)

    def state(self, prefix):
        txt = self.ask("mm.seq.state()")
        check(txt.startswith(prefix + "\t"), "transport mismatch")
        return [int(x) for x in txt.split("\t")[3:]]


def measure(usb, uart):
    # Both requests are outstanding at the same time. Match every numbered reply.
    times = []
    for i in range(64):
        start = time.monotonic_ns()
        write(usb.port, f"x*100+{i}\n")
        write(uart.port, f"x*100+{i}\n")
        check(
            receive(uart.port) == str(2200 + i) and receive(usb.port) == str(1100 + i),
            "reply mismatch",
        )
        times.append(round((time.monotonic_ns() - start) / 1000))
    save("Both", "x*100+i for i=0..63", "128/128 checked replies")
    return times


def run(open_cdc, bridge):
    rows.clear()
    with open_cdc() as c:
        before = Console("CDC", c).ask("!probe")
        check("rx=0,0 " in before and "rx_errors=0,0" in before, "pre-bridge input")
    with bridge() as u:
        uart = Console("UART0", u)
        with open_cdc() as c:
            usb = Console("CDC", c)
            startup = usb.ask("!probe")
            check(
                "rx=0,0 " in startup and "rx_errors=0,0" in startup,
                "stray startup input",
            )
            uart.ask(":pwd", "/")
            usb.ask("!zero", "OK")
            check("Lua 0 B" in uart.status(), "not idle")
            usb.ask("?6*7", "42")
            uart.ask("6*7", "42")
            usb.partial("x=1")
            uart.partial("x=2")
            usb.ask("1; print(x+1)", "12")
            uart.ask("2; print(x+1)", "23")
            check("stack 24576" in usb.status(), "missing lease")
            usb.ask("!probe")
            times = measure(usb, uart)
            usb.ask("mm.seq.recordStart()", "read\tplay\t0")
            usb.partial("mm.seq.recordStart('fir")
        save("CDC", "[close · DTR low]")
        time.sleep(0.07)
        check("#0 " not in uart.status(), "CDC session survived disconnect")
        uart.ask("x", "22")
        uart.ask("mm.seq.recordStart('firstNote')", "applied\tfirstNote\t1")
        with open_cdc() as c:
            usb = Console("CDC", c)
            usb.ask("x", "nil")
            usb.ask("mm.seq.recordStart()", "read\tfirstNote\t1")
            usb.partial("mm.seq.recordStart('pl")
            uart.ask("mm.seq.recordStart()", "read\tfirstNote\t1")
            usb.ask("ay')", "applied\tplay\t2")
            uart.ask("mm.seq.record(3)", "true")
            usb.state("false\t3\t-1")
            usb.ask("mm.seq.play()", "true")
            time.sleep(0.24)
            uart.ask("mm.seq.note(50,74)", "true")
            frame, n = usb.state("true\t-3\t3")
            check(frame >= 11520 and n >= 1, "take not advancing")
            usb.ask("mm.seq.recordStart('firstNote')", "busy\tplay\t2")
            uart.ask("mm.seq.note(50,0)", "true")
            check(
                uart.ask("mm.seq.stop()").startswith("false\t-3\t-1\t"), "stop failed"
            )
            usb.ask("mm.seq.recordStart('firstNote')", "applied\tfirstNote\t3")
            uart.ask("mm.seq.recordStart()", "read\tfirstNote\t3")
            uart.ask("mm.seq.record(3)", "true")
            usb.ask("mm.seq.note(53,0)", "true")
            uart.state("false\t3\t-1")
            usb.ask("mm.seq.note(53,80)", "true")
            before = uart.state("true\t-3\t3")
            usb.ask("exit", "closed")
            uart.ask("exit", "closed")
            check("Lua 0 B" in uart.status(), "Lua remaining after exit")
            time.sleep(0.07)
            after = usb.state("true\t-3\t3")
            check(after[0] > before[0] + 3000, "transport stopped with Lua")
            uart.ask("mm.seq.note(53,0)", "true")
            uart.ask(":panic", "silenced")
            usb.state("false\t-3\t-1")
            usb.ask("mm.seq.play()", "false")
            uart.ask(":resume", "resumed")
            usb.state("false\t-3\t-1")
            usb.ask("!probe")
            usb.partial("!pro")
        time.sleep(0.07)
        with open_cdc() as c:
            usb = Console("CDC", c)
            usb.ask("?2+3", "5")
            usb.ask("x=71; print(x)", "71")
            uart.ask("x=82; print(x)", "82")
            uart.partial("x=99")
    # UART bridges cannot infer session boundaries. Empty peer buffers and reset explicitly.
    save("UART0", "[bridge off, reopen and drain]")
    with bridge() as u:
        uart = Console("UART0", u)
        u.reset_input_buffer()
        write(u, "\x1d")
        save("UART0", "Ctrl-]")
        uart.ask("x", "nil")
        uart.ask("x=82; print(x)", "82")
        with open_cdc() as c:
            usb = Console("CDC", c)
            usb.ask("x", "nil")
            uart.ask("mm.seq.play()", "true")
            write(c, "while true do end\n")
            save("CDC", "while true do end")
            time.sleep(0.035)
            uart.ask("x", "82")
            uart.ask(":panic", "silenced")
            uart.state("false\t-3\t-1")
            uart.ask(":resume", "resumed")
            write(c, "\x03")
            reply = receive(c)
            save("CDC", "Ctrl-C", reply)
            check(reply == "interrupted", "interrupt failed")
            check("#0 " not in usb.status(), "busy workspace")
            err = usb.ask("string.rep('x',50000)")
            check(err.startswith("ERR") and "memory" in err, "allocation limit")
            usb.ask(":pwd", "/")
            usb.ask("21*2", "42")
            # Deliberately leave CDC unread while foreground Lua is still producing output.
            noise = "for i=1,512 do print(string.rep('z',191)) mm.sleep(1) end"
            write(c, noise + "\n")
            save("CDC", noise + " [reader paused]")
            time.sleep(0.37)
            uart.ask("mm.seq.recordStart()", "read\tfirstNote\t3")
            uart.ask("x", "82")
            time.sleep(0.4)
            status = uart.status()
            lost = re.search(r"port 0 dropped ([1-9][0-9]*) bytes", status)
            check(lost, "no measured backpressure")
            # Drain the bytes that reached the driver before changing client.
            c.timeout = 0.04
            data = c.read(100000)
            check(data and set(data) <= set(b"z\n"), "unexpected stream bytes")
            save("CDC", "[drain]", str(len(data)) + " bytes")
            check(int(lost[1]) + len(data) == 512 * 192, "unaccounted output")
        time.sleep(0.07)
        with open_cdc() as c:
            usb = Console("CDC", c)
            usb.ask("mm.seq.recordStart()", "read\tfirstNote\t3")
            # Apply before disconnect, deliberately delay the reply past DTR low.
            command = (
                "local a,b,c=mm.seq.recordStart('play'); mm.sleep(400); print(a,b,c)"
            )
            write(c, command + "\n")
            save("CDC", command + " [close before reply]")
            time.sleep(0.045)
            uart.ask("mm.seq.recordStart()", "read\tplay\t4")
        time.sleep(0.45)
        with open_cdc() as c:
            usb = Console("CDC", c)
            usb.ask("mm.seq.recordStart()", "read\tplay\t4")
            uart.ask("x", "82")
            check("rx_errors=0,0" in usb.ask("!probe"), "UART receive errors")
            uart.ask("exit", "closed")
            usb.ask("exit", "closed")
            final = usb.status()
            check(
                "Lua 0 B" in final and "stack 0 | contexts 0" in final,
                "final Lua lease",
            )
    (root / "build-r43/trial.json").write_text(
        json.dumps({"events": rows, "pair_us": times}, indent=2) + "\n"
    )
