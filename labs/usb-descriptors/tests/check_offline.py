"""Run extracted file with a Web Serial shim relaying commands to the real bench."""

import json
import subprocess
import sys
import wave
from pathlib import Path

from playwright.sync_api import sync_playwright

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
from console import Console
from studio import samples

with Console() as c, sync_playwright() as pw:
    assert not c.send("status")["streams"]
    browser = pw.chromium.launch()
    page = browser.new_page(viewport={"width": 1050, "height": 780})
    page.context.set_offline(True)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))

    def serial(command):
        result = c.send(command.strip())
        return (json.dumps(result) if isinstance(result, dict) else result) + "\n"

    page.expose_function("serialCommand", serial)
    page.goto(Path("build/offline/START.HTM").resolve().as_uri())
    assert page.evaluate("!!navigator.serial")
    page.evaluate("""() => {
        let queue;
        navigator.serial.requestPort=async()=>({
            open:async()=>{}, close:async()=>{},setSignals:async()=>{},
            readable:new ReadableStream({start(c){queue=c}}),
            writable:new WritableStream({async write(bytes){
                const result=await serialCommand(new TextDecoder().decode(bytes));
                queue.enqueue(new TextEncoder().encode(result));
            }})
        });
    }""")
    page.set_default_timeout(4000)
    try:
        page.click("#connect")
        page.wait_for_selector("#chord:enabled")
        page.select_option("#port", "6")
        with subprocess.Popen(
            [
                "arecord",
                "-q",
                "-D",
                c.board["pcm"],
                "-c4",
                "-r48000",
                "-fS16_LE",
                "-d2",
                "build/offline.wav",
            ]
        ) as rec:
            page.wait_for_timeout(540)
            page.click("#chord")
            page.wait_for_timeout(300)
            assert c.send("status")["studio"][:3] == [1, 6, 4]
            page.screenshot(path="build/offline.png")
            page.wait_for_timeout(1030)
            assert c.send("status")["studio"][2] == 0
            assert rec.wait(timeout=4) == 0
        with wave.open("build/offline.wav") as wav:
            audio = samples(wav.readframes(wav.getnframes()))
            assert max(audio) > 1000 and not any(audio[-4800:])
            print("Chord peak", max(audio))
        page.set_viewport_size({"width": 350, "height": 800})
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
        page.click("#connect")
        page.wait_for_function("!port")
        assert not errors, errors
    finally:
        c.send("quiet")
        browser.close()
