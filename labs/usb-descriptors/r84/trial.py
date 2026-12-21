"""One bounded Studio UI trial. Python supplies the Chromium serial transport only.
The PC opens A's verified USB digital IN device. No monitor, mic or playback client.
"""

import contextlib
import json
from pathlib import Path
import subprocess
import time
import serial
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
url = (
    "http://"
    + subprocess.check_output(["hostname", "-I"], text=True).split()[0]
    + ":8111/"
)
READ = "mm.seq.recordStart()"
STATE = "mm.seq.state()"
STORE = "mm.seq.storage()"
SCOPE = "!scope"
ALLOWED = {
    s + "\n"
    for s in [
        READ,
        STATE,
        STORE,
        SCOPE,
        "mm.seq.play()",
        "mm.seq.stop()",
        "mm.seq.record(3)",
        "mm.seq.recordStart('play')",
        "mm.seq.recordStart('firstNote')",
        "local a,b,c=mm.seq.recordStart('play'); mm.sleep(600); print(a,b,c)",
    ]
}
ALLOWED.add("mm.seq.recordStart('fir")
HOST = """Object.defineProperty(navigator,'serial',{value:{
  requestPort:async()=>({
    open:()=>bridge84('open'), setSignals:()=>bridge84('dtr'),
    close:()=>bridge84('close'),
    readable:{getReader:()=>({
      read:async()=>({value:new TextEncoder().encode(await bridge84('read')),done:false}),
      cancel:async()=>{},releaseLock:()=>{}
    })},
    writable:{getWriter:()=>({
      write:(data)=>bridge84('write',new TextDecoder().decode(data)),releaseLock:()=>{}
    })}
  })
}});
for(const k of ['mediaDevices','requestMIDIAccess','usb'])Object.defineProperty(navigator,k,{value:undefined});
window.AudioContext=class{ constructor(){throw Error("No sound device allowed")} };"""


def need(value, what):
    if not value:
        raise ValueError(what)


@contextlib.contextmanager
def studio():
    # Keep the host shim on the reviewed static page. Disable bench APIs.
    with sync_playwright() as pw:
        browser = pw.chromium.launch(
            args=["--mute-audio", "--disable-audio-output", "--no-proxy-server"]
        )
        try:
            page = browser.new_page(viewport={"width": 1280, "height": 920})
            page.set_default_timeout(3400)

            def local(route):
                req = route.request
                if (
                    req.method != "GET"
                    or not req.url.startswith(url)
                    or "/api" in req.url
                ):
                    return route.abort()
                name = req.url[len(url) :] or "index.html"
                if name not in (
                    "index.html",
                    "app.js",
                    "sound.js",
                    "music.js",
                    "style.css",
                    "model.js",
                    "studio.js",
                    "covers.js",
                    "weact.js",
                ):
                    return route.abort()
                response = route.fetch(timeout=2000, max_redirects=0)
                if name in ("index.html", "app.js", "style.css", "sound.js", "music.js"):
                    need(response.body() == (root / "web" / name).read_bytes(), name)
                route.fulfill(response=response)

            page.route("**/*", local)
            yield page
        finally:
            browser.close()


def test(folder, live, uart, discover, node, card):
    log = (folder / "events.jsonl").open("x")
    start = time.monotonic_ns()
    port = None

    def save(kind, **data):
        log.write(
            json.dumps(
                dict(us=(time.monotonic_ns() - start) // 1000, kind=kind, **data)
            )
            + "\n"
        )
        log.flush()

    def pause(seconds):
        until = time.monotonic() + seconds
        while time.monotonic() < until:
            live()
            time.sleep(0.01)

    def line(p):
        until = time.monotonic() + 1
        data = b""
        while time.monotonic() < until and len(data) < 550:
            live()
            data += p.read_until(size=550 - len(data))
            if data.endswith(b"\n"):
                return data.decode("ascii")
        raise TimeoutError("Incomplete serial response " + repr(data[:100]))

    def send(p, s):
        live()
        need(p.write(s.encode("ascii")) == len(s), "short serial write")

    def panel(command, expected=None):
        send(uart, command + "\n")
        value = line(uart).strip()
        print("Panel replay", command, value, flush=True)
        save("uart", command=command, value=value)
        if expected is not None:
            need(value == expected, command + " -> " + value)
        return value

    def close():
        nonlocal port
        if port:
            try:
                port.dtr = False
            finally:
                port.close()
                port = None
                save("close")

    def serial_io(action, text=None):
        nonlocal port
        live()
        if action == "open":
            need(not port and discover() == (node, card), "CDC changed")
            port = serial.Serial(
                str(node), 115200, timeout=0.05, write_timeout=0.35, exclusive=True
            )
            save("open")
        elif action == "dtr":
            port.dtr = True
        elif action == "close":
            close()
        elif action == "write":
            need(text in ALLOWED, "Unreviewed CDC command")
            save("send", text=text)
            send(port, text)
        elif action == "read":
            value = line(port)
            save("reply", value=value.strip())
            return value
        else:
            raise ValueError(action)

    def button(name):
        live()
        sel = "#s84-link" if name == "link" else f'[data-session="{name}"]'
        page.locator(sel).click()
        page.wait_for_function(
            "document.getElementById('s84-controls').getAttribute('aria-busy')==='false'"
        )
        result = json.loads(page.locator("#s84-controls").get_attribute("data-result"))
        print("Studio", name, result, flush=True)
        save("ui", action=name, **result)
        need("error" not in result, str(result))
        return result

    def expect(name, mode, rev, answer=None):
        x = button(name)
        need(x["current"] == f"read\t{mode}\t{rev}", name)
        if answer:
            need(x["answer"] == answer, name + " reply")
        dirty = "clean" if mode == "play" else "dirty"
        need(
            x["storage"] == f"ramOnly\tplay\t{dirty}\t0\tmediaClosed", "Storage changed"
        )
        return x

    def action(name, mode, rev, status="applied"):
        return expect(name, mode, rev, f"{status}\t{mode}\t{rev}")

    uart.timeout = 0.05
    uart.write_timeout = 0.4
    try:
        with studio() as page:
            page.expose_function("bridge84", serial_io)
            page.add_init_script(HOST)
            page.on("pageerror", lambda e: print("Page error", e, flush=True))
            page.goto(url + "#sessions", wait_until="domcontentloaded")
            page.locator("#s84-controls details summary").click()
            initial = expect("link", "play", 0)
            need(initial["state"].startswith("false\t-3\t-1\t"), "Not idle")
            button("partial")
            pause(0.08)
            panel(READ, "read\tplay\t0")
            panel("mm.seq.recordStart('firstNote')", "applied\tfirstNote\t1")
            expect("link", "firstNote", 1)
            action("play", "play", 2)
            panel(READ, "read\tplay\t2")
            panel("mm.seq.record(3)", "true")
            need(
                expect("read", "play", 2)["state"].startswith("false\t3\t-1\t"),
                "Not armed",
            )
            expect("start", "play", 2, "true")
            pause(0.24)
            panel("mm.seq.note(50,74)", "true")
            busy = action("firstNote", "play", 2, "busy")
            need(
                busy["state"].startswith("true\t-3\t3\t")
                and int(busy["state"].split()[3]) >= 11520,
                "Busy transport",
            )
            panel("mm.seq.note(50,0)", "true")
            expect("stop", "play", 2)
            action("firstNote", "firstNote", 3)
            # Verify first-note triggering using R43's actual note binding.
            expect("arm", "firstNote", 3, "true")
            panel("mm.seq.note(53,0)", "true")
            need(
                panel(STATE).startswith("false\t3\t-1\t"), "Release triggered recording"
            )
            panel("mm.seq.note(53,80)", "true")
            need(panel(STATE).startswith("true\t-3\t3\t"), "Attack missing")
            panel("mm.seq.note(53,0)", "true")
            expect("stop", "firstNote", 3)
            pause(0.09)
            need(discover() == (node, card), "USB changed")
            with (folder / "capture.log").open("xb") as err:
                cmd = [
                    "arecord",
                    "--device=hw:" + str(card) + ",0",
                    "--format=S16_LE",
                    "--rate=48000",
                    "--channels=2",
                    "--duration=15",
                    "--file-type=raw",
                    "--period-size=480",
                    "--buffer-size=9600",
                    str(folder / "return.s16"),
                ]
                print("Digital IN", cmd, flush=True)
                capture = subprocess.Popen(
                    cmd, stderr=err, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL
                )
                try:
                    pause(0.38)
                    need(capture.poll() is None, (folder / "capture.log").read_text())
                    baseline = expect("read", "firstNote", 3)
                    need("input=1" in baseline["scope"], "UAC stream missing")
                    expect("start", "firstNote", 3, "true")
                    pause(0.35)
                    expect("read", "firstNote", 3)
                    button("link")
                    pause(0.42)
                    panel(READ, "read\tfirstNote\t3")
                    panel(STATE)
                    expect("link", "firstNote", 3)
                    pause(0.18)
                    # Board applies the edit. The private Lua job sleeps before printing.
                    button("lost")
                    pause(0.12)
                    panel(READ, "read\tplay\t4")
                    panel(STATE)
                    pause(0.56)
                    expect("link", "play", 4)
                    # Same firstNote -> play edit via the UART panel replay.
                    action("firstNote", "firstNote", 5)
                    button("link")
                    pause(0.15)
                    panel("mm.seq.recordStart('play')", "applied\tplay\t6")
                    pause(0.32)
                    expect("link", "play", 6)
                    pause(0.44)
                    expect("read", "play", 6)
                    expect("stop", "play", 6)
                    pause(0.24)
                    expect("read", "play", 6)
                    need(capture.poll() is None, "Capture ended early")
                finally:
                    if capture.poll() is None:
                        capture.terminate()
                        try:
                            capture.wait(timeout=1)
                        except subprocess.TimeoutExpired:
                            capture.kill()
                            capture.wait()
            pause(0.16)
            final = expect("read", "play", 6)
            need("input=0" in final["scope"], "Capture open")
            panel(READ, "read\tplay\t6")
            panel(STORE, "ramOnly\tplay\tclean\t0\tmediaClosed")
            button("link")
    finally:
        close()
        log.close()
