"""Run extracted file with a Web Serial shim relaying commands to the real bench."""

import os
import select
import subprocess
import sys
from pathlib import Path

from playwright.sync_api import sync_playwright

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
from console import Console

with Console() as c, sync_playwright() as pw:
    assert not c.send("status")["streams"]
    browser = pw.chromium.launch()
    page = browser.new_page(viewport={"width": 1200, "height": 998})
    page.context.set_offline(True)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))

    def serial(command):
        os.write(c.fd, command.encode())
        data = b""
        while select.select([c.fd], [], [], 0.015)[0]:
            data += os.read(c.fd, 4096)
        return data.decode()

    page.expose_function("serialCommand", serial)
    page.goto(Path("build/duet-site/START.HTM").resolve().as_uri())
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
    page.set_default_timeout(12000)
    try:
        page.click("#connect")
        page.wait_for_selector("#play:enabled")
        page.click("#patch12")
        page.click("#patch23")
        page.wait_for_function("previous.duet[0]===2 && previous.duet[1]===3")
        with subprocess.Popen(
            [
                "arecord",
                "-q",
                "-D",
                c.board["pcm"],
                "-c2",
                "-r48000",
                "-fS16_LE",
                "-d4",
                "build/ui-duet.wav",
            ]
        ) as rec:
            for k in "agzc":
                page.keyboard.down(k)
            page.wait_for_function("previous.duet[2]===2 && previous.duet[3]===2")
            page.screenshot(path="build/duet.png", full_page=True)
            for k in "agzc":
                page.keyboard.up(k)
            page.click("#play")
            page.wait_for_function(
                "document.getElementById('log').textContent.includes('Duet complete')"
            )
            assert rec.wait(timeout=6) == 0
        page.click("#run")
        page.wait_for_function("document.getElementById('log').textContent.includes('Done')")
        for line in ["lua", "?6*7", "exit"]:
            page.fill("#cmd", line)
            page.press("#cmd", "Enter")
            page.wait_for_timeout(200)
        assert "42" in page.inner_text("#log"), page.inner_text("#log")
        page.set_viewport_size({"width": 350, "height": 800})
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
        page.click("#stop")
        page.click("#connect")
        page.wait_for_function("!port")
        assert not errors, errors
        print("Duet UI passed")
    finally:
        c.send("quiet")
        browser.close()
