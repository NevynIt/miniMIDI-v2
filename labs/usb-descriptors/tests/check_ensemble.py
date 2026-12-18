"""Offline Playwright with the Web Serial stream relayed to the bench Pico."""

import base64
import os
import select
import subprocess
import sys
import time
from pathlib import Path

from playwright.sync_api import sync_playwright

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
from console import Console

studio = "--studio" in sys.argv
demo = "studio" if studio else "ensemble"
site = Path(f"build/{demo}-site").resolve()
with Console() as c, sync_playwright() as pw:
    s = c.send("status")
    assert (
        s["engine"][1]
        and "images" in s
        and not s["streams"]
        and not s["engine"][0]
        and not s["duet"][4]
    )
    c.send("quiet")
    browser = pw.chromium.launch()
    page = browser.new_page(viewport={"width": 1200, "height": 975})
    page.context.set_offline(True)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("console", lambda e: print(e.text[:180]) if e.type == "error" else None)
    page.set_default_timeout(6000)

    def serial(cmd):
        os.write(c.fd, cmd.encode())
        data = b""
        while select.select(
            [c.fd],
            [],
            [],
            0.5
            if cmd.startswith("@") and not (b"\x1e" in data and data.endswith(b"\n"))
            else 0.009,
        )[0]:
            data += os.read(c.fd, 4096)
        if "ERR" in str(data):
            print("Refused", cmd[:40], data[:80])
        return data.decode()

    def tab(name):
        page.click('nav a[href="#' + name + '"]')
        page.wait_for_function('Ensemble.active==="' + name + '"')
        page.wait_for_timeout(330)

    def status():
        return page.evaluate("Ensemble.status")

    def snap(name):
        page.screenshot(path=f"build/{demo}-" + name + ".png", full_page=True)

    # Feed the monitor one second of actual stereo USB capture. Only device
    # discovery, permission dialogs and the physical output are substituted.
    def usb_audio():
        clip = Path(f"build/{demo}-monitor.wav")
        subprocess.run(
            [
                "arecord",
                "-q",
                "-D",
                c.board["pcm"],
                "-c2",
                "-r48000",
                "-fS16_LE",
                "-twav",
                "--period-size=48",
                "--buffer-size=1536",
                "-d1",
                clip,
            ],
            check=True,
            timeout=4,
        )
        return base64.b64encode(clip.read_bytes()).decode()

    page.expose_function("usbAudio", usb_audio)
    page.expose_function("serialCommand", serial)
    try:
        for n in ["SYNTH", "SEQ", "LUA", "PATCH", "START"]:
            page.goto((site / (n + ".HTM")).as_uri())
            page.wait_for_function("typeof Ensemble!=='undefined'")
            page.wait_for_timeout(200)
            assert (
                page.evaluate("Ensemble.active")
                == {
                    "START": "home",
                    "SYNTH": "synth",
                    "SEQ": "sequencer",
                    "PATCH": "patchbay",
                    "LUA": "lua",
                }[n]
            )
        page.evaluate("""() => {
            let queue;
            const sink=AudioContext.prototype.setSinkId;
            AudioContext.prototype.setSinkId=function(id) {
                if(id!=="phones") throw Error("Would feed back into the Pico");
                window.monitorBus=this;
                return sink.call(this,{type:"none"});
            };
            navigator.mediaDevices.enumerateDevices=async()=>[
                {kind:'audioinput',label:'Line in (miniMIDI Studio)',deviceId:'capture',groupId:'pico'},
                {kind:'audiooutput',label:'miniMIDI Studio',deviceId:'unsafe',groupId:'pico'},
                {kind:'audiooutput',label:'Headphones',deviceId:'phones',groupId:'pc'}
            ];
            navigator.mediaDevices.getUserMedia=async({audio})=>{
                if(audio===true)return new MediaStream();
                if(audio.deviceId.exact!=="capture")throw Error("Wrong input");
                const ctx=window.monitorBus, bus=ctx.createMediaStreamDestination();
                const data=Uint8Array.from(atob(await usbAudio()),x=>x.charCodeAt(0));
                const clip=ctx.createBufferSource();
                clip.buffer=await ctx.decodeAudioData(data.buffer);
                clip.connect(bus);
                clip.start(ctx.currentTime+.1);
                return bus.stream;
            };
            navigator.serial.requestPort=async()=>({
                open:async()=>{}, close:async()=>{},setSignals:async()=>{},
                readable:new ReadableStream({start(c){queue=c}}),
                writable:new WritableStream({async write(bytes){
                    const result=await serialCommand(new TextDecoder().decode(bytes));
                    queue.enqueue(new TextEncoder().encode(result));
                }})
            });
        }""")
        page.click("#plug")
        page.wait_for_function("!!Ensemble.status")
        if studio:
            from studio_browser import play

            play(page, tab, status, snap)
            assert not errors, errors
            print("Studio passed")
            sys.exit(0)
        page.click("#goShow")
        page.wait_for_function("Ensemble.status.seq[1]===1")
        page.wait_for_function('document.getElementById("u0").textContent.includes("%")')
        page.click("#listen")
        page.wait_for_function("document.getElementById('audible').textContent==='Pico signal'")
        assert page.locator("#speaker option").count() == 2
        print("launched", status())
        snap("home")
        tab("sequencer")
        step = page.locator('#sequencer button[data-at="2"]').first
        step.click()
        page.wait_for_function("Ensemble.status.seq[5]===126")
        snap("sequencer")
        step.click()
        page.wait_for_function("Ensemble.status.seq[5]===125")
        tab("patchbay")
        page.get_by_text("Echo answers", exact=False).first.click()
        page.wait_for_function("Ensemble.status.fx[0]===1 && Ensemble.status.audio[5]===2")
        snap("patchbay")
        print("routed", status())
        page.click("#plug")
        page.wait_for_function("!Ensemble.status")
        page.wait_for_timeout(460)
        s = c.send("status")
        assert s["seq"][1]
        time.sleep(0.35)
        assert c.send("status")["seq"][3] != s["seq"][3]
        page.click("#plug")
        page.wait_for_function("!!Ensemble.status")
        page.click("#panic")
        page.wait_for_function("!Ensemble.status.engine[0]")
        tab("synth")
        page.locator("#svSlots button").nth(1).click()
        page.select_option("#svBank", index=2)
        page.click("#svLoad")
        page.click("#svBuild")
        page.wait_for_selector("#svUpload:enabled")
        page.click("#svUpload")
        page.wait_for_function("Ensemble.status.images[1]!==0")
        page.wait_for_timeout(280)
        page.locator("#svSlots button").nth(1).focus()
        for k in "adg":
            page.keyboard.down(k)
        page.wait_for_function("Ensemble.status.duet[3]===3")
        snap("synth")
        print("installed", status())
        for k in "adg":
            page.keyboard.up(k)
        page.wait_for_function("!Ensemble.status.duet[3]")
        page.click("#panic")
        tab("lua")
        page.click("#lua [data-t=run]")
        page.wait_for_function("Ensemble.status.duet[4]>0")
        snap("lua")
        page.wait_for_function(
            "document.querySelector('#lua [data-t=out]').textContent.includes('Tide ended')",
            timeout=16000,
        )
        print("lua", status())
        page.click("#panic")
        tab("synth")
        # Compile and install every factory and alternate draft with the
        # exact offline compiler from this drive. Check the device hash.
        for slot in range(3):
            page.locator("#svSlots button").nth(slot).click()
            for index in (1, 2, 0):
                page.select_option("#svBank", index=index)
                page.click("#svLoad")
                page.click("#svBuild")
                page.wait_for_selector("#svUpload:enabled")
                checksum = page.evaluate("""async()=>{
                    const b=await Ensemble.compile(document.getElementById('svCode').value);
                    return new DataView(b.buffer,b.byteOffset,b.byteLength).getUint32(b.length-4,true);
                }""")
                page.click("#svUpload")
                page.wait_for_function(
                    "([slot, hash]) => Ensemble.status.images[slot]===hash && !document.getElementById('svUpload').disabled",
                    arg=[slot, checksum],
                )
                print("installed", slot + 1, index, hex(checksum))
        before = status()["images"]
        refused = page.evaluate("""async()=>{
            const b=await Ensemble.compile(document.getElementById('svCode').value);
            b[b.length-1]^=1;
            try { await Ensemble.upload(3,b) } catch(e) {return e.message}
            return "";
        }""")
        assert "rejected install" in refused, refused
        assert page.evaluate("Ensemble.send('status')")["images"] == before
        page.set_viewport_size({"width": 350, "height": 800})
        for name in ["synth", "sequencer", "patchbay", "lua", "home"]:
            tab(name)
            width = page.evaluate("document.documentElement.scrollWidth")
            print("width", name, width)
            assert width <= 350, (name, width)
        page.click("#panic")
        page.click("#plug")
        page.wait_for_function("!Ensemble.status")
        assert not errors, errors
        print("passed")
    except Exception:
        snap("failure")
        print(
            "failed",
            errors,
            status(),
            page.inner_text("#notice"),
            page.locator("#synth").inner_text()[:460],
        )
        raise
    finally:
        browser.close()
        time.sleep(0.1)
        import termios

        termios.tcflush(c.fd, termios.TCIFLUSH)
        c.send("quiet")
