"""Check the gallery language and home links with the Labs Playwright installation."""

import sys
from urllib.parse import urljoin

from playwright.sync_api import sync_playwright


def check_mmedia(browser, base):
    """Exercise the gallery copy, including the worklet at a nested URL."""
    page = browser.new_page()
    page.set_default_timeout(10000)
    failures = []
    page.on("pageerror", lambda exc: failures.append(str(exc)))
    page.on("response", lambda r: failures.append(r.url) if r.status >= 400 else None)
    page.goto(base)
    page.locator('#workbenches a[href="mmedia/"]').click()
    page.wait_for_selector("article .tile")
    assert page.locator("article").count() == 87
    page.click("#sound")
    page.click("#demo")
    page.wait_for_selector("dialog[open] #keys button")
    page.click("#closePlay")
    page.click("#toggle")
    page.click("#abPlay")
    page.wait_for_function("Number(document.querySelector('#timeline').value) > 0")
    page.locator(".abSide").last.click()
    assert "Copper Pluck" in page.inner_text("#abStatus")
    page.reload()
    page.wait_for_selector("#compare")
    page.locator("header .brand").press("Enter")
    page.wait_for_url(base)
    assert not failures, failures
    page.close()
    print("mMedia catalog, demo, A/B worklet, comparison reload and keyboard return passed")


def check_studio(browser, base):
    """Switch languages during a performance with unsaved drafts in both editors."""
    page = browser.new_page(locale="en-US")
    page.set_default_timeout(10000)
    errors, prompts = [], []
    page.on("pageerror", lambda exc: errors.append(str(exc)[:180]))

    def dismiss(dialog):
        prompts.append(dialog.message)
        dialog.dismiss()

    page.on("dialog", dismiss)
    page.goto(urljoin(base, "studio/?lang=it"))
    picker = page.locator("#studio-language")
    assert picker.input_value() == "it"
    page.get_by_role("button", name="Attiva audio", exact=True).click()
    page.get_by_role("button", name="Disattiva audio", exact=True).wait_for()
    page.get_by_role("button", name="▶ Simula Pico").click()
    page.wait_for_function("Ensemble.status?.sim && Ensemble.status.blocks > 100 && signal.value > 0")
    assert "Battuta" in page.inner_text("#songState")
    assert page.inner_text("#set4 .subtitle") == "Lua scrive la melodia"
    assert page.inner_text("#set1 .subtitle") == "Accordi a sei voci"
    page.click("#storeBoot")
    assert prompts and "progetto di avvio" in prompts[-1]
    page.click("nav a[href='#synth']")
    assert page.inner_text("#svBuild") == "Compila"
    assembly = page.input_value("#svCode") + "\n; Playing · Record"
    page.fill("#svCode", assembly)
    page.click("nav a[href='#sequencer']")
    assert page.inner_text("#sq-mode") == "Modifica colpo"
    page.click("nav a[href='#patchbay']")
    assert page.inner_text("[data-pb=tour]") == "Suona Night Ferry"
    page.click("nav a[href='#lua']")
    assert page.inner_text("[data-t=run]") == "▶ Esegui configurazione"
    assert "picco" in page.inner_text("[data-t=meter]")
    lua = 'print("Play · Stop")'
    page.fill("[data-t=code]", lua)
    blocks = page.evaluate("Ensemble.status.blocks")
    picker.select_option("en")
    assert page.url.endswith("?lang=en#lua")
    assert page.inner_text("#simulate") == "End simulation"
    assert page.inner_text("[data-t=run]") == "▶ Run detached"
    page.wait_for_function("n => Ensemble.status?.blocks > n && Ensemble.status.show[4]", arg=blocks)
    picker.select_option("it")
    assert page.input_value("#svCode") == assembly
    assert page.input_value("[data-t=code]") == lua
    assert page.input_value("[data-t=pick]") == "Read transport"
    page.click("nav a[href='#home']")
    page.click("#simulate")
    page.wait_for_function("!Ensemble.status")
    page.locator("#deck .brand").click()
    assert page.locator("html").get_attribute("lang") == "it"
    page.locator('.launch[href="studio/"]').click()
    # The selector precedes the embedded WASM and the language initializer.
    page.wait_for_load_state("load")
    assert picker.input_value() == "it"
    assert not errors, errors
    page.close()
    print("Studio playback, prompts, draft preservation and language preference passed")


def check_experiments(page):
    """Trace a proposal back to its experiment and audition the reply at bar three."""
    assert page.locator(".tile svg").count() == 37
    assert page.locator(".opening img").evaluate("img => img.naturalWidth > 0")
    page.click('.tile[data-entry="R105"]')
    page.click('#related [data-entry="I1"]')
    assert "Idea 1" in page.inner_text("#picinfo")
    page.click("#back")
    assert "R105" in page.inner_text("#picinfo")
    page.press("#close", "Escape")
    page.click("#showideas")
    assert page.locator(".tile svg").count() == 75
    page.select_option("#which", "D")
    assert page.locator(".tile").count() == 2
    page.click("#showrounds")
    page.click('[data-cue="2"]')
    page.click("#listen")
    page.wait_for_selector('#listen[aria-pressed="true"]')
    assert "Bell" in page.inner_text("#cue")
    page.click('[data-take="1"]')
    assert "alone" in page.inner_text("#cue")
    page.click("#sound")
    assert page.locator("#listen").get_attribute("aria-pressed") == "false"
    assert page.evaluate("localStorage.getItem('minimidi.sound')") == "off"


def check(browser, base):
    errors = []
    page = browser.new_page(locale="it-IT")
    page.on("pageerror", lambda exc: errors.append(str(exc)[:180]))
    page.set_default_timeout(10000)
    page.goto(base)
    assert page.locator("html").get_attribute("lang") == "it"
    page.get_by_text("English", exact=True).click()
    assert page.locator("h1").inner_text() == "Six sets. One Pico."
    page.goto(base)
    assert page.locator("html").get_attribute("lang") == "en"
    links = page.locator("main a:visible:not([download]):not([href^='#'])")
    english = set(links.evaluate_all("links => links.map(a => a.href)"))
    page.get_by_text("Italiano", exact=True).press("Enter")
    assert page.title() == "miniMIDI Labs · Suona nel browser"
    assert page.locator("h1").inner_text().split() == "Sei brani. Un solo Pico.".split()
    assert page.locator(".covers img").first.get_attribute("src") == "sets-it.png"
    assert links.count() > 0
    italian = set(links.evaluate_all("links => links.map(a => a.href)"))
    assert italian == english
    downloads = page.locator("a[download]").evaluate_all("aa => aa.map(a => a.href)")
    assert len(set(downloads)) == 20
    for board in ("pico", "pico2"):
        assert base + f"firmware/APC-Live-{board}.uf2" in downloads
    for url in downloads:
        assert url.startswith(base + "firmware/") and url.endswith(".uf2")
        # Pages can gzip the transfer. Check decoded UF2 blocks, not Content-Length.
        response = page.request.get(url)
        data = response.body()
        assert response.ok and data and len(data) % 512 == 0, url
        assert all(data[i:i+8] == b"UF2\nWQ]\x9e" for i in range(0, len(data), 512)), url
        response.dispose()
    for width in (320, 390, 768, 1150):
        page.set_viewport_size({"width": width, "height": 900})
        assert page.evaluate("document.documentElement.scrollWidth <= innerWidth"), width
    page.locator("header .home").click()
    assert page.url == base
    pages = italian | {urljoin(base, name) for name in (
        "patchbay/Patchbay.html", "sequencer/miniMIDI-sequencer.html",
        "apc-emulator/pocket/", "apc-emulator/r101/", "apc-emulator/r135/",
        "stack-boot/r104.html", "stack-boot/r126.html", "stack-boot/r137.html", "stack-boot/r144.html",
    )}
    for url in sorted(pages):
        assert url.startswith(base), url
        # The rig holds a SharedWorker connection. Wait for its initial state.
        if url == base + "virtual-rig/":
            assert page.goto(url).ok, url
            page.wait_for_selector("#listen:enabled")
            assert not page.locator(".roomLink").count()
            for filename in ("Stack.html", "Rehearsal.html", "Patch-views.html"):
                page.wait_for_selector(f'a[href="{filename}"]')
        elif url == base + "virtual-rig/three/":
            assert page.goto(url).ok, url
            page.wait_for_selector("#panic:enabled")
        else:
            assert page.goto(url, wait_until="networkidle", timeout=30000).ok, url
        if url in (base + "apc-emulator/surfaces.html", base + "audio-buffers/"):
            page.wait_for_selector("#play:enabled")
        if url == base + "sequencer/jump.html":
            page.wait_for_selector("#exact:enabled")
        if url == base + "afterglow/":
            assert page.inner_text("#r29-count") == "314"
            page.click('[data-tick="703"]')
            assert "Rejoined" in page.inner_text("#r29-mode")
            page.press("#r29-position", "End")
            assert page.inner_text("#r29-count") == "1,246"
        if url == base + "apc-emulator/experiments/":
            check_experiments(page)
        if url == base + "apc-emulator/pair.html":
            assert page.locator("apc-key-25:defined").count() == 2
        if url.startswith(base + "apc-emulator/live/"):
            page.wait_for_selector("apc-key-25:defined")
            page.wait_for_function("document.querySelector('#status').textContent.startsWith('Virtual')")
            assert page.inner_text("#play") == "▶ Play"
            if url.endswith("#pads"):
                assert page.inner_text("#view") == "Play"
                assert page.eval_on_selector("apc-key-25",
                    "d => [16,17,24,25].map(n => d.led(n).brightness)") == [10, 25, 50, 100]
            elif url.endswith("#brightness"):
                assert page.inner_text("#view") == "32 steps"
                assert page.input_value("#brightness") == "1"
            else:
                download = page.request.get(urljoin(url, page.get_attribute("#offline", "href")))
                assert download.ok and b"LivePanel" in download.body()
                download.dispose()
        if url == base + "apc-emulator/r101/":
            page.wait_for_selector("#play:enabled")
        if url == base + "stack-boot/r126.html":
            page.wait_for_selector("#tap:enabled")
        if url == base + "stack-boot/r144.html":
            page.wait_for_selector("#start:enabled")
            assert page.inner_text("#start") == "Start rehearsal"
        if url == base + "stack-boot/":
            page.wait_for_selector("[data-board=B]:enabled")
            page.select_option("#tail", "1")
            assert page.locator("#save").is_disabled()
            page.select_option("#ram", "1")
            page.wait_for_selector("#save:enabled")
        if url == base + "object-store/":
            page.wait_for_selector("#meters .meter")
        if url == base + "object-store/#studio":
            page.wait_for_selector("#files button")
        if url == base + "sequencer/Afterimage-AB.html":
            page.wait_for_selector("#play:enabled")
        if url == base + "studio/":
            page.locator("#deck nav a[href='#synth']").click()
            page.locator("#deck nav a[href='#home']").click()
            assert page.locator("#home").is_visible()
        logo = page.locator("header a[href], .rigbar a.labbrand, a[aria-label^=miniMIDI][href]").filter(has_text="miniMIDI")
        assert logo.count() == 1 and logo.evaluate("a => a.href") == base, url
        logo.click()
        page.wait_for_url(base)
        assert page.locator("html").get_attribute("lang") == "it", url
        assert page.locator("[aria-current=true]").inner_text() == "Italiano"
    page.close()
    assert not errors, errors
    print(f"English and Italian, four widths, {len(pages)} home links passed")


if __name__ == "__main__":
    with sync_playwright() as pw:
        browser = pw.chromium.launch(args=["--mute-audio"])
        check(browser, sys.argv[1])
        check_mmedia(browser, sys.argv[1])
        check_studio(browser, sys.argv[1])
        browser.close()
