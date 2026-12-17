"""Browser checks for a locally served lab. Use --live only with exclusive bench access."""

import argparse
import json
import subprocess
from pathlib import Path

from playwright.sync_api import sync_playwright


def download(page, selector):
    with page.expect_download() as e:
        page.click(selector)
    return Path(e.value.path()).read_bytes()


def test_offline(p):
    p.wait_for_selector("#export:enabled")
    native = json.loads(subprocess.check_output(["build/profile"]))
    assert download(p, "#export") == native["header"].encode()
    assert json.loads(download(p, "#save")) == native
    for url, asset in (
        ("/six.uf2", "miniMIDI-rp2040-six.uf2"),
        ("/dsp-vm-pico.zip", "dsp-vm-pico.zip"),
    ):
        path = Path("artifacts") / asset
        if path.exists():
            assert download(p, f'a[href="{url}"]') == path.read_bytes()
    p.click('[data-ch="6"]')
    assert p.locator("#export").is_disabled()
    assert p.locator("#validation").inner_text().startswith("Full-speed")
    p.click('[data-ch="2"]')
    for n in range(1, 7):
        p.click(f'[data-ports="{n}"]')
        assert p.locator("#cables input:visible").count() == n
        assert p.evaluate("profile.midiPorts") == n
        if n == 1:
            assert json.loads(download(p, "#save"))["midiPorts"] == 1
    p.fill("#cable5", "Clock")
    p.click('[data-ports="1"]')
    p.click('[data-ports="6"]')
    assert p.input_value("#cable5") == "Clock"
    p.fill("#name", "Main")
    p.fill("#cable0", "Keys")
    saved = json.loads(download(p, "#save"))
    assert saved["strings"][9] == "Keys"
    p.fill("#cable2", "Keys")
    assert p.locator("#save").is_disabled()
    p.click("#reset")
    saved["header"] = "Discard this header"

    def upload(contents):
        p.set_input_files(
            "#file", {"name": "patch.json", "mimeType": "application/json", "buffer": contents}
        )

    upload(json.dumps(saved).encode())
    p.wait_for_function("document.getElementById('cable0').value==='Keys'")
    assert download(p, "#export").startswith(b"#pragma once\n#define MM_CHANNELS 2")
    assert p.input_value("#cable5") == "Clock"
    assert p.locator("#cables input:visible").count() == 6
    upload(b"{}")
    p.wait_for_selector("#error:visible")
    assert p.input_value("#name") == "Main"
    native.pop("midiPorts")
    upload(json.dumps(native).encode())
    p.wait_for_selector("#cable5", state="hidden")
    assert p.locator("#cables input:visible").count() == 4
    p.click("#reset")
    assert p.locator("#eplist tr").count() == 10
    p.click('[data-format="hex"]')
    assert p.locator("#hex").text_content().startswith("0000    12 01")
    p.click('[data-format="eps"]')
    p.click('[data-page="bench"]')
    assert p.is_visible("#offline")
    if Path("artifacts/results.json").exists():
        p.click('[data-page="results"]')
        p.wait_for_selector("[data-solo]")
        assert p.locator("[data-solo]").count() == 4
        data = json.loads(Path("artifacts/results.json").read_text())
        assert f"{data['endurance']['host']['checked']:,}" in p.locator("#evidence").inner_text()
        p.click("#evidence summary")
        assert p.locator("#evidence details tbody tr").count() == len(data["loads"])
        p.click('[data-solo="1"]')
        p.wait_for_function("!!source")
        assert (
            download(p, 'a[href="/miniMIDI-rp2040-4x4.uf2"]')
            == Path("artifacts/miniMIDI-rp2040-4x4.uf2").read_bytes()
        )
        assert (
            download(p, '#results a[href="/studio.uf2"]')
            == Path("artifacts/miniMIDI-rp2040-studio.uf2").read_bytes()
        )
        assert p.locator("#studio-results tbody tr").count() == 8
        p.click("#solo-wet")
    p.click('[data-page="designer"]')


def test_studio(p):
    p.wait_for_selector("#studio:visible")
    # Inspect what the monitor actually submits to Web Audio.
    p.evaluate("""() => {
        window.playedPeak = 0;
        const start = AudioBufferSourceNode.prototype.start;
        AudioBufferSourceNode.prototype.start = function(...args) {
            for (const x of this.buffer.getChannelData(0))
                window.playedPeak = Math.max(window.playedPeak, Math.abs(x));
            return start.apply(this,args);
        };
    }""")
    p.click("#listen")
    p.wait_for_function("telemetry.streams===1 && telemetry.studio[0]===7 && !locked")
    assert p.locator("#record").is_disabled()
    p.locator("#chord").hover()
    p.mouse.down()
    p.wait_for_function("telemetry.studio[2]===6")
    p.wait_for_function("window.playedPeak > 0.01")
    assert p.locator("#instant i").count() == 2
    p.mouse.up()
    p.wait_for_function("telemetry.studio[2]===0")
    ports = p.evaluate("telemetry.midi.length")
    assert p.locator("#cable option").count() == ports
    p.select_option("#cable", str(ports))
    p.wait_for_function("telemetry.studio[1]===telemetry.midi.length && !locked")
    p.select_option("#return", "2")
    p.evaluate("window.playedPeak=0")
    p.click("#phrase")
    p.keyboard.down("a")
    p.wait_for_function("telemetry.streams===3 && telemetry.studio[2]===1")
    p.wait_for_function("window.playedPeak > 0.01")
    p.select_option("#return", "3")
    p.keyboard.up("a")
    p.wait_for_function("telemetry.streams===1 && telemetry.studio[2]===0")
    p.click("#listen")
    p.wait_for_function("telemetry.streams===0")
    assert not p.is_visible("#error"), p.inner_text("#error")
    p.click("#reverb")
    p.wait_for_function("telemetry.studio[0]===3 && !locked")
    for width in [320, 390, 768, 1024, 1360]:
        p.set_viewport_size({"width": width, "height": 920})
        assert p.evaluate("document.documentElement.scrollWidth<=innerWidth"), width
    p.click("#quiet")
    p.wait_for_function("telemetry.studio[0]===0 && !locked")


def test_live(p):
    p.click("#connect")
    p.wait_for_selector("#online:visible")
    p.click('[data-page="designer"]')
    count = p.evaluate("telemetry.midi.length")
    p.click(f'[data-ports="{count}"]')
    assert "Bytes match Pico" in p.inner_text("#compare")
    p.click('[data-page="bench"]')
    p.click("#quiet")
    p.wait_for_function("!locked")
    if p.evaluate("!!telemetry.engine"):
        p.click("#arm")
        p.wait_for_function("telemetry.engine[0]===1 && !locked")
        p.click("#arm")
        p.wait_for_function("telemetry.engine[0]===0 && !locked")
        p.click("#connect")
        p.wait_for_selector("#offline")
        return
    test_studio(p)
    p.fill(".sig:first-child input[type=number]", "330")
    p.press(".sig:first-child input[type=number]", "Enter")
    p.wait_for_function("!locked")
    p.click('[data-index="0"]')
    p.wait_for_function("telemetry.tones===1 && !locked")
    p.click("#record")
    p.wait_for_selector(".wave button")
    assert abs(float(p.locator(".wave b").first.inner_text().split()[0]) - 330) < 0.2
    p.locator(".wave button").first.click()
    p.wait_for_function("!!source")
    p.click("#loop")
    p.wait_for_function("telemetry.loop===1 && !locked")
    p.click("#echo")
    p.wait_for_function("telemetry.echo===1 && !locked")
    p.click("#quiet")
    p.wait_for_function("!telemetry.loop && !telemetry.echo && !telemetry.tones && !locked")
    p.click("#clear")
    p.wait_for_function("!locked")
    p.click("#dsp")
    p.click("#run")
    p.wait_for_function("telemetry.streams===3 && locked")
    p.wait_for_function("!locked", timeout=12000)
    assert "Passed" in p.inner_text("#last"), p.inner_text("#last")
    p.click("#connect")
    p.wait_for_selector("#offline")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--live", action="store_true")
    ap.add_argument("--url", default="http://127.0.0.1:8111")
    args = ap.parse_args()
    with sync_playwright() as pw:
        browser = pw.chromium.launch()
        errors = []
        page = browser.new_page(viewport={"width": 1360, "height": 930})
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.on("dialog", lambda dialog: dialog.dismiss())
        page.set_default_timeout(5000)
        page.goto(args.url)
        test_offline(page)
        if args.live:
            test_live(page)
        for width in [320, 390, 768, 1024, 1360]:
            page.set_viewport_size({"width": width, "height": 840})
            for view in ["designer", "bench", "results"]:
                page.click(f"[data-page={view}]")
                page.wait_for_timeout(120)
                assert page.evaluate("document.documentElement.scrollWidth<=innerWidth"), (
                    view,
                    width,
                )
        assert not errors, errors
        print("Playwright checks passed")
        browser.close()
