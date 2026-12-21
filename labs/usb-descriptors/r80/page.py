"""Static downloads and the actual Studio WASM bundle. No bench or physical I/O."""

from pathlib import Path
import sys
import urllib.request
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "host"))
from pages import content

url = sys.argv[1].rstrip("/") + "/"
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
check = {
    "": "web/index.html",
    "app.js": "web/app.js",
    "style.css": "web/style.css",
    "weact.js": "web/weact.js",
    "covers.js": "studio/covers.js",
    "studio/START.HTM": "build/studio/START.HTM",
    "miniMIDI-WeAct-Studio.zip": "artifacts/miniMIDI-WeAct-Studio.zip",
    "miniMIDI-WeAct-Studio.uf2": "artifacts/miniMIDI-WeAct-Studio.uf2",
    "upload.py": "r80/upload.py",
    "WeAct.md": "r80/README.md",
}
for href, path in check.items():
    with opener.open(url + href, timeout=5) as response:
        assert response.read() == content(path), path
print("10 live resources match disk")
out = root / "build/r80"
out.mkdir(exist_ok=True, parents=True)
# Use the actual file origin as Jill does on the MSC drive. A plain HTTP
# container IP lacks the secure context to select an explicitly silent sink.
local = (root / "build/studio/START.HTM").as_uri()
with sync_playwright() as pw:
    browser = pw.chromium.launch(
        args=[
            "--mute-audio",
            "--disable-audio-output",
            "--use-fake-device-for-media-stream",
            "--no-proxy-server",
        ]
    )
    page = browser.new_page(viewport={"width": 1280, "height": 920})
    page.set_default_timeout(6000)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))

    def require_static(route):
        req = route.request
        if (
            req.method != "GET"
            or (not req.url.startswith(url) and req.url != local)
            or "/api" in req.url
        ):
            errors.append(req.url[:96])
            route.abort()
        else:
            route.continue_()

    page.route("**/*", require_static)
    page.add_init_script("""
        Object.defineProperty(navigator,'serial',{value:undefined});
        Object.defineProperty(navigator,'requestMIDIAccess',{value:undefined});
        Object.defineProperty(navigator,'mediaDevices',{value:undefined});
        window.AudioContext = class extends window.AudioContext {
            constructor(opts) {
                super({...opts, sinkId: {type: 'none'}});
                if(this.sinkId?.type!=='none') throw Error('Silent sink required');
            }
        };
    """)
    get = page.locator
    page.goto(url, wait_until="networkidle")
    get('a[href="#weact"]').click()
    get("#weact-view").wait_for()
    assert (
        page.url == url + "#weact"
        and get(".brand").get_attribute("href") == "/minimidi"
    )
    assert not get("#connect").is_visible()
    assert get("#w80-sets button").count() == 6, errors
    for i in range(6):
        btn = get("#w80-sets button").nth(i)
        btn.click()
        assert btn.get_attribute("aria-pressed") == "true"
        assert btn.inner_text().splitlines()[-1].strip() in get("#w80-tip").inner_text()
    for a in get(".w80-kit a").all():
        href = a.get_attribute("href")
        with page.expect_download() as save:
            a.click()
        assert save.value.suggested_filename == href
        assert save.value.path().read_bytes() == (root / check[href]).read_bytes()
    assert get("#w80-cmd").inner_text() == "python upload.py --port COM6 status"
    get("#w80-uart").click()
    assert (
        "H2.24" in get("#w80-wire").inner_text()
        and "H2.21" in get("#w80-wire").inner_text()
    )
    get("#w80-task").select_option("install")
    get("#w80-port").fill("/dev/ttyUSB0")
    assert (
        get("#w80-cmd").inner_text()
        == "python3 upload.py --port /dev/ttyUSB0 install miniMIDI-WeAct-Studio.uf2"
    )
    for width in (1280, 1111, 1011, 955, 945, 912, 801, 800, 651, 621, 582, 390, 320):
        page.set_viewport_size({"width": width, "height": 920})
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth"), width
        assert page.evaluate(
            """() => [...document.querySelectorAll('nav button,#w80-sets button')]
            .every(b=>b.scrollWidth<=b.clientWidth+1)"""
        ), width
        if width in (1280, 390):
            page.screenshot(path=out / f"weact-{width}.png", full_page=True)
    get('[data-page="hub"]').click()
    assert get("#hub-view").is_visible()
    get('[data-page="weact"]').click()
    page.reload(wait_until="networkidle")
    assert get("#weact-view").is_visible()
    print(
        "Four browser downloads, six tips, two links, 13 widths and hash routes passed"
    )
    page.set_viewport_size({"width": 1280, "height": 920})
    get('#weact-view a[href="studio/START.HTM"]').click()
    page.wait_for_load_state("networkidle")
    assert get("#deck .brand").get_attribute("href") == "/minimidi"
    page.goto(local, wait_until="load")
    assert get("#deck .brand").get_attribute("href") == "#home"
    get("#simulate").click()
    get('#set5[aria-pressed="true"]').wait_for()
    for i in range(6):
        get(f"#set{i}").click()
        get(f'#set{i}[aria-pressed="true"]').wait_for()
        assert "Bar" in get("#songState").inner_text()
        print("Silent browser", get("#songState").inner_text())
    page.wait_for_function(
        'document.querySelector("#songState").textContent.includes("Bar 2")'
    )
    get("#panic").click()
    page.wait_for_function(
        'document.querySelector("#songState").textContent.includes("Stopped")'
    )
    get("#simulate").click()
    assert not errors, errors
    browser.close()
    print("Real START.HTM, WASM, silent sink, advancing bars and Stop all passed")
