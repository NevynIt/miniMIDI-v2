"""Test the complete extracted collection offline without requesting any hardware."""

import tempfile
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile

from playwright.sync_api import sync_playwright

with tempfile.TemporaryDirectory() as d:
    site = Path(d)
    with ZipFile("build/miniMIDI-Showcase.zip") as z:
        assert not z.testzip()
        z.extractall(site)
    for line in (site / "SHA256SUMS.txt").read_text().splitlines():
        digest, name = line.split("  ", 1)
        assert sha256((site / name).read_bytes()).hexdigest() == digest
    with sync_playwright() as pw:
        b = pw.chromium.launch()
        context = b.new_context(viewport={"width": 1100, "height": 795})
        p = context.new_page()
        p.context.set_offline(True)
        errors = []
        p.on("pageerror", lambda e: errors.append(str(e)))
        p.goto((site / "START.html").as_uri())
        p.set_default_timeout(3900)
        for i in range(5):
            p.locator("aside button").nth(i).click()
            p.wait_for_function("document.querySelector('audio').currentTime>.25")
            if i == 0:
                p.wait_for_timeout(1450)
                p.screenshot(path="build/ensemble-showcase.png", full_page=True)
            for link in ["pico", "pico2", "guide", "editor"]:
                asset = site / p.locator("#" + link).get_attribute("href")
                assert asset.stat().st_size > 100
                if link == "editor":
                    editor = p.context.new_page()
                    editor.on("pageerror", lambda e: errors.append(str(e)))
                    editor.goto(asset.as_uri())
                    editor.wait_for_timeout(160)
                    assert len(editor.inner_text("body")) > 50
                    editor.close()
                if link.startswith("pico"):
                    with p.expect_download() as e:
                        p.click("#" + link)
                    assert e.value.path().read_bytes() == asset.read_bytes()
            print(p.locator("h1").inner_text(), p.locator("#clock").inner_text(), flush=True)
        p.set_viewport_size({"width": 350, "height": 815})
        assert p.evaluate("document.documentElement.scrollWidth") == 350
        assert not errors, errors
        p.click("footer a")
        p.click("#play")
        p.wait_for_function("document.querySelector('audio').currentTime>.25")
        print("All five tracks, five editors, ten downloads and CPU tour passed")
        b.close()
