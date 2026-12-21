"""Test the public bundle, the R9 example and local edits in muted Chromium."""
import base64
import csv
import io
import json
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory
import xml.etree.ElementTree as ET
from zipfile import ZipFile

from playwright.sync_api import sync_playwright

lab = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(lab / "tools"))
from wiring import GALLERY, gitlab_bundle, render_explorer  # noqa: E402


def check_bundle(archive):
    gitlab_bundle(archive)
    with ZipFile(archive) as z:
        assert set(z.namelist()) == {".gitlab-ci.yml", "public/index.html", "public/LICENSE"}
        html = z.read("public/index.html").decode()
        assert z.read("public/LICENSE") == (lab.parents[1] / "LICENSE").read_bytes()
    assert html == render_explorer(standalone=True)
    assert not re.search(r"@@\w+@@|\.codex-attachments|/workspace/|/home/|/mnt/data/|file://", html)
    # The only embedded pictures are code-drawn vectors. Check their contents too.
    images = re.findall(r'data:image/([\w+.-]+);base64,([A-Za-z0-9+/=]+)', html)
    assert images
    for mime, blob in images:
        assert mime == "svg+xml"
        root = ET.fromstring(base64.b64decode(blob, validate=True))
        assert not any(e.tag.split("}")[-1] in ("image", "script", "foreignObject")
                       for e in root.iter())
    return html


def exercise(page, html, folder):
    url = "https://pages.invalid/group/wiring/"
    errors = []

    def fixture(route):
        if route.request.url == url:
            return route.fulfill(content_type="text/html", body=html)
        errors.append(route.request.url)
        return route.abort()

    page.route("**/*", fixture)
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("websocket", lambda socket: errors.append(socket.url))
    page.set_default_timeout(4000)
    page.goto(url)
    loc = page.locator
    assert loc(".brand").get_attribute("href") == GALLERY
    assert "138 checked leads" in loc("#saveState").inner_text()
    assert "White B6" in loc("#traceLabel").inner_text()
    assert loc("#allTraces [data-kind=guess]").count() > 0
    assert loc("#allTraces [data-kind=saved]").count() > 0
    loc("#guessSwitch").click()
    assert loc("#allTraces [data-kind=guess]").count() == 0
    assert loc("#allTraces [data-kind=saved]").count() > 0
    loc("#guessSwitch").click()
    loc("#showTraces").click()
    assert loc("#allTraces g").count() == 0
    loc("#tryTrace").click()
    loc("#showPair").click()
    loc("#confirmGuess").click()
    assert "confirmed" in loc("#traceLabel").inner_text()
    loc("#undoWire").click()
    assert loc("#confirmGuess").is_visible()
    loc("#confirmGuess").click()
    page.reload()
    assert "saved" in loc("#traceLabel").inner_text()
    assert loc("#allTraces g").count() == 0

    def download(button):
        with page.expect_download() as info:
            button.click()
        dest = folder / info.value.suggested_filename
        info.value.save_as(dest)
        return dest

    backup = download(loc("#saveBench"))
    record = json.loads(backup.read_bytes())
    original = json.loads((lab / "wiring/example.json").read_bytes())
    assert record["checked"] == original["checked"]
    assert record["edits"]["33"]["fitted"]
    assert record["edits"]["95"]["sleeve"] == "blue"
    assert record["benchReport"]["stripAdapter"]["rgb.5"]["hole"] == "Blue A1"
    assert record["benchReport"]["groundCount"]["traced"]["Blue A8"] == "D GND"
    assert record["handReview"] == {"returns": "Traced"}

    loc("#saveOptions").click()

    def button(name):
        return page.get_by_role("button", name=name, exact=True)

    wire_list = download(button("Cable list · CSV"))
    rows = list(csv.reader(io.StringIO(wire_list.read_text(encoding="utf-8-sig"))))
    assert any(line[0] == "121" and "direct feed" in line[-1] for line in rows)
    exported = download(button("Save my HTML"))
    button("Start empty").click()
    button("Restore bench").click()
    assert "0 checked leads" in loc("#saveState").inner_text()
    loc("#fileOpen").click()
    loc("#openFile").set_input_files(backup)
    button("Restore bench").click()
    assert "138 checked leads" in loc("#saveState").inner_text()
    assert "saved" in loc("#traceLabel").inner_text()

    loc("#wireMode").click()
    loc("#diagram").click()
    assert loc("#diagramPick").is_visible()
    loc("#diagram").click()
    loc("#allConnected").click()
    assert loc("#catalog [data-row]:visible").count() > 100
    loc("#pinsMode").click()
    loc("#handToggle").click()
    assert loc("#handBox").is_visible()
    loc("#handToggle").click()
    page.unroute("**/*", fixture)
    page.context.set_offline(True)
    page.goto(exported.as_uri())
    assert "138 checked leads" in loc("#saveState").inner_text()
    assert "saved" in loc("#traceLabel").inner_text()
    assert not errors, errors


if __name__ == "__main__":
    with TemporaryDirectory() as output, sync_playwright() as pw:
        dest = Path(output)
        page_html = check_bundle(dest / "pages.zip")
        browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
        exercise(browser.new_page(), page_html, dest)
        browser.close()
        print("Pages archive, vector art, R9 traces, filters, undo, backup and offline copy OK")
