"""Check the running workbench through its container address. Never operate a board."""

from pathlib import Path
import sys
import urllib.request
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
url = sys.argv[1].rstrip("/") + "/"
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
for resource in ["", "app.js", "style.css", "model.js"]:
    with opener.open(url + resource, timeout=4) as response:
        assert (
            response.read()
            == (
                root
                / ("build" if resource == "model.js" else "web")
                / (resource or "index.html")
            ).read_bytes()
        )
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--mute-audio"])
    page = browser.new_page()
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))

    def require_static(route):
        req = route.request
        if req.method != "GET" or not req.url.startswith(url) or "/api" in req.url:
            errors.append(req.url)
            route.abort()
        else:
            route.continue_()

    page.route("**/*", require_static)
    page.goto(url + "#hub", wait_until="networkidle")
    get = page.locator
    assert get("#hub-view").is_visible()
    assert get("#h79-clock").is_visible() and not get("#connect").is_visible()
    assert get(".brand").get_attribute("href") == "/minimidi"
    assert get("[data-socket]").count() == 7, (errors, get("#error").text_content())
    page.set_default_timeout(4000)
    out = root / "build/r79"

    def select(group, index):
        get(f'[data-{group}="{index}"]').click()

    def scene(index):
        select("scene", index)

    def socket(index):
        select("socket", index)

    def stream(index):
        select("stream", index)

    def fits(width):
        assert page.evaluate("document.documentElement.scrollWidth") <= width, width
        assert page.evaluate(
            "[...document.querySelectorAll('nav button, #hub-view button')].every(b=>b.scrollWidth <= b.clientWidth+1)"
        ), width

    for i, name in enumerate(
        ["discover", "band", "unplug", "twins", "capacity", "seventh"]
    ):
        scene(i)
        if i in (2, 3):
            assert "checksum matches" in get("#h79-reference").inner_text()
        if get("#h79-release").is_enabled():
            get("#h79-release").click()
        with page.expect_download() as download:
            get("#h79-export").click()
        lines = download.value.path().read_bytes()
        expected = (root / f"r79/results/{name}.jsonl").read_bytes()
        if get("#h79-release").is_disabled() and i in (0, 5):
            # No streams to release in an idle inventory. Native also tests
            # an explicit no-op release, which is hidden in the workbench.
            expected = expected[: expected.rfind(b"\n", 0, -1) + 1]
        assert lines == expected, name

    scene(1)
    assert "5,376" in get("#h79-resources").inner_text()
    get("#h79-remove").click()
    get("#h79-step").click()
    assert "24,000" in get('[data-counter="3"]').inner_text()
    assert "3,840" in get("#h79-resources").inner_text()
    select("plug", 0)
    assert not get(".h79-option.live").count()
    get("#h79-play").click()
    page.wait_for_function(
        "document.getElementById('h79-clock').textContent!=='500 ms'"
    )
    get("#h79-play").click()
    socket(2)
    for expected in ["19 96 00 15", "19 96 00 00"]:
        get("#h79-pad").click()
        assert expected in get("#h79-note").inner_text()
    socket(4)
    select("plug", 2)
    stream(2)
    assert "Another APC" in get("#h79-note").inner_text()
    scene(4)
    stream(1)
    assert "Periodic budget exceeded" in get("#h79-note").inner_text()
    socket(1)
    stream(6)
    socket(0)
    stream(1)
    assert "800 / 960" in get("#h79-resources").inner_text()
    get("#h79-release").click()
    get("#h79-limit").check()
    stream(0)
    assert "64 B packet limit" in get("#h79-note").inner_text()
    scene(5)
    assert "Six devices" in get("#h79-note").inner_text()
    socket(0)
    get("#h79-remove").click()
    socket(6)
    select("plug", 4)
    assert "DIN adapter" in get("#h79-detail").inner_text()
    get("#h79-remove").click()
    socket(0)
    get("#h79-import summary").click()
    raw = get("#h79-hex").input_value()
    get("#h79-hex").fill("0902")
    get("#h79-form button").click()
    assert "Invalid configuration" in get("#h79-note").inner_text()
    get("#h79-hex").fill(raw)
    get("#h79-form button").click()
    assert "1234:5678" in get("#h79-detail").inner_text()
    stream(0)
    get("#h79-step").click()
    assert "31 reads" in get("#h79-detail").inner_text()
    # Exercise tablet and phone breakpoints.
    widths = [
        1366,
        1111,
        1024,
        951,
        930,
        812,
        801,
        768,
        655,
        570,
        530,
        501,
        440,
        390,
        375,
        366,
        320,
    ]
    for width in widths:
        page.set_viewport_size({"width": width, "height": 920})
        for i in [1, 3, 4, 5]:
            scene(i)
            fits(width)
            if width in (1366, 390) and i == 1:
                page.screenshot(path=str(out / f"hub-{width}.png"), full_page=True)
    for nav in ["roles", "concert", "hub", "designer", "hub"]:
        get(f'[data-page="{nav}"]').click()
        assert page.url == url + ("#" + nav if nav != "designer" else "")
        assert get("#hub-view").is_visible() == (nav == "hub")
    assert not errors, errors
    browser.close()
    print(
        "R79 static lab passed. Six trace downloads, custom device, APC ownership, overload retry, hotplug and",
        len(widths),
        "widths.",
    )
