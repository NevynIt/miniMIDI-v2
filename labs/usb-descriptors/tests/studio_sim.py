"""Run the embedded Studio application with its WASM Pico entirely offline."""

import json
import sys
import time
from pathlib import Path

from playwright.sync_api import sync_playwright
from studio_browser import play


def run(site):
    root = Path("build/studio-sim")
    root.mkdir(exist_ok=True, parents=True)
    with sync_playwright() as pw:
        browser = pw.chromium.launch(channel="chromium", args=["--mute-audio"])
        page = browser.new_page(viewport={"width": 1260, "height": 1100})
        page.context.set_offline(True)
        page.set_default_timeout(6500)
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.on("console", lambda m: errors.append(m.text[:300]) if m.type == "error" else None)
        page.add_init_script("""
          window.grants = 0;
          window.AudioContext = class extends window.AudioContext {
            constructor(options) { super({...options, sinkId: {type:"none"}}); }
          };
          navigator.mediaDevices.getUserMedia = navigator.requestMIDIAccess = () => {
            window.grants++;
            throw Error("Unexpected request for a physical device");
          };
          Object.defineProperty(navigator, "serial", { value: undefined });
        """)
        page.goto(site.resolve().as_uri())

        def status():
            return page.evaluate("Ensemble.status")

        def tab(name):
            page.click('nav a[href="#' + name + '"]')
            page.wait_for_function("target=>Ensemble.active===target", arg=name)
            page.wait_for_timeout(330)

        def snap(name):
            page.screenshot(path=root / (name + ".png"))

        try:
            start = time.monotonic()
            page.click("#simulate")
            page.wait_for_function("Ensemble.status?.sim && Ensemble.status.blocks>100")
            print("Offline start in %.2fs" % (time.monotonic() - start))
            assert not status()["script"] and status()["automation"][0] and status()["show"][0] == 5
            page.wait_for_function("signal.value > 0.02 && signalR.value > 0.02")
            assert page.is_hidden("#plug") and page.is_hidden("#usbLoad")
            assert page.evaluate("grants") == 0
            assert status()["renderMs"] > 0
            if page.is_visible("#listen"):
                page.click("#listen")
                page.wait_for_function("!signal.value && !signalR.value")
                page.click("#listen")
                page.wait_for_function("signal.value > 0.02 && signalR.value > 0.02")
            else:
                # The portable page gates the output after the stereo meters.
                for enabled in (True, False):
                    page.click("#mm-sound")
                    assert page.evaluate("mmSound.enabled") == enabled
                    assert page.get_attribute("#mm-sound", "aria-pressed") == str(enabled).lower()
            # Test the actual console and background scheduler before the
            # complete shared bench sequence resets the scene and edits it.
            tab("lua")
            cmd = page.locator("#lua [data-t=cmd]")
            cmd.fill("eval mm.sleep(40) print(123 * 456)")
            cmd.press("Enter")
            page.wait_for_function(
                "document.querySelector('#lua [data-t=out]').textContent.includes('56088')"
            )
            tab("home")
            # Exercise each editor draft and portable project through the
            # actual worker, not a simulated serial response.
            for i, name in enumerate(("light", "glass", "train", "ferry", "tide", "afterglow")):
                page.click(f"#set{i}")
                page.wait_for_function(
                    "i=>Ensemble.status.show[0]===i && Ensemble.status.show[4] && Ensemble.status.automation[0]",
                    arg=i,
                )
                tab("lua")
                code = page.locator("#lua [data-t=code]")
                text = code.input_value()
                assert f'p.load("{name}.sqc")' in text
                draft = text.replace("p.start()", f"p.tempo({131+i})\np.start()")
                code.fill(draft)
                page.click("#lua [data-t=run]")
                page.wait_for_function("i=>Ensemble.status.seq[2]===131+i", arg=i)
                tab("home")
                page.click("#takeLead")
                page.wait_for_function("!Ensemble.status.automation[0]")
                page.click("#takeLead")
                page.wait_for_function("Ensemble.status.automation[0] && !Ensemble.status.script")
                with page.expect_download() as downloading:
                    page.click("#saveFile")
                path = root / (name + ".mms")
                downloading.value.save_as(path)
                assert json.loads(path.read_text())["editors"]["lua"]["source"] == draft
                page.click(f"#set{(i+1)%6}")
                page.wait_for_function("i=>Ensemble.status.show[0]!==i", arg=i)
                page.once("dialog", lambda dialog: dialog.accept())
                page.set_input_files("#chooseFile", path)
                page.wait_for_function(
                    "i=>Ensemble.status.show[0]===i && Ensemble.status.seq[2]===131+i && "
                    "Ensemble.status.automation[0] && Ensemble.status.seq[3]>0",
                    arg=i,
                )
                assert code.input_value() == draft
                print("Edited and reopened", name)
            play(page, tab, status, snap, simulation=True)
            page.wait_for_function("!Ensemble.status")
            assert page.is_visible("#plug")
            assert page.evaluate("grants") == 0
            page.set_viewport_size({"width": 1260, "height": 1100})
            page.reload()
            page.click("#simulate")
            page.wait_for_function("Ensemble.status?.sim && Ensemble.status.blocks>100")
            page.click("#set3")
            page.wait_for_function("Ensemble.status.show[0]===3")
            page.evaluate("Ensemble.send('master 73')")
            page.click("#storeBoot")
            page.wait_for_function("Ensemble.status.boot===1")
            assert "browser" in page.inner_text("#saveState")
            page.reload()
            page.click("#simulate")
            page.wait_for_function("Ensemble.status?.boot && Ensemble.status.show[0]===3")
            assert status()["master"] == 73 and status()["show"][4]
            page.click("#clearBoot")
            page.wait_for_function("!Ensemble.status.boot")
            page.click("#simulate")
            page.wait_for_function("!Ensemble.status")
            assert not errors, errors
            print("Studio WASM passed · live console, projects, boot recall and teardown")
        except Exception:
            print("errors", errors[:5], "notice", page.inner_text("#notice"), status())
            snap("failed")
            raise
        finally:
            browser.close()


if __name__ == "__main__":
    run(Path(sys.argv[1]) if len(sys.argv) > 1 else Path("build/studio/START.HTM"))
