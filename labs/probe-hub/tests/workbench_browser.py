"""Browser checks. Default is synthetic, never opens a real operator socket.
Pass --physical only with an assigned three-YD workbench and an idle probe.
"""

from pathlib import Path
import argparse
import json
import time

from playwright.sync_api import sync_playwright


def simulated_socket(socket, apc=1):
    def respond(op):
        if op == "demo-for-test":
            socket.send(json.dumps(dict(paired=True)))
            return
        if op == "wrong":
            socket.close(code=1008, reason="Pairing failed")
            return
        slots = (
            [1, 2, 3]
            if op == "check"
            else [3] if op.startswith(("pad", "devices")) else [2]
        )
        rows = []
        for slot in slots:
            row = dict(
                slot=slot,
                role="ABC"[slot - 1],
                at=int(time.time() * 1000),
                ms=4,
                rx=42,
                tx=2,
                errors=0,
                overflow=0,
            )
            if slot == 3:
                row["devices"] = dict(hubs=2, studio=1, audio=1, apc=apc)
            if op not in ("check", "devices"):
                row["output"] = op
            rows.append(row)
        socket.send(json.dumps(dict(action=op, rows=rows)))

    socket.on_message(respond)


def exercise(page, physical, apc=True):
    page.locator("#pair").click()
    page.locator("#key").fill("wrong")
    page.locator("#connect").click()
    page.wait_for_function(
        'document.querySelector("#error").innerText.includes("Unable")', timeout=5000
    )
    key = (
        Path(".private/operator.key").read_text().strip()
        if physical
        else "demo-for-test"
    )
    page.locator("#key").fill(key)
    page.locator("#connect").click()
    page.locator("#log").get_by_text("3 of 3 boards verified", exact=False).wait_for(
        timeout=5000
    )
    assert page.locator("#apc").inner_text() == ("LED ready" if apc else "Missing")
    assert page.locator("#hubs").inner_text() == "2 found"
    print("Paired and verified three targets. Running lights.")
    page.wait_for_timeout(650)
    page.locator("#tour").click()
    page.locator("#log").get_by_text("Light test complete", exact=False).wait_for(
        timeout=30000
    )
    assert not page.locator("#pads .lit").count()
    messages = page.locator("#log").inner_text()
    assert "B · ledB21" in messages and "B · Clear acknowledged" in messages
    assert ("padR00" in messages) == apc
    assert ("B only" in messages) != apc
    assert page.locator("#pixel").input_value() == "21"
    if physical:
        for i, role in enumerate("ABC", 1):
            page.wait_for_timeout(500)
            page.locator(f'[data-op="echo{i}"]').click()
            page.locator("#log").get_by_text(
                f"{role} · 10/10 CRC matches", exact=False
            ).wait_for(timeout=5000)
        page.wait_for_timeout(500)
        page.locator('[data-op="devices"]').click()
        page.wait_for_function(
            'document.querySelector("#log p").textContent.includes("3 devices found")',
            timeout=5000,
        )
    print(page.locator("#log").inner_text())
    page.locator("#pair").click()
    page.wait_for_function('!document.body.classList.contains("paired")')


def main(physical):
    with sync_playwright() as pw:
        browser = pw.chromium.launch()
        for w, h in [(1390, 980), (390, 844), (820, 1010), (320, 820), (1070, 920)]:
            page = browser.new_page(viewport=dict(width=w, height=h))
            errors = []
            page.on("pageerror", lambda e: errors.append(str(e)))
            prefix = "" if physical else "minimidi/probe-hub/"
            if not physical:
                # Model the proxy stripping exactly one prefix for every asset.
                def prefix_route(route):
                    url = route.request.url.replace("/minimidi/probe-hub/", "/")
                    if url.endswith("/observations.json"):
                        route.fulfill(
                            json=dict(
                                probe=True,
                                camera=False,
                                rows=[],
                                ports=None,
                                now=int(time.time() * 1000),
                            )
                        )
                    else:
                        route.continue_(url=url)

                page.route("**/minimidi/probe-hub/**", prefix_route)
                page.route_web_socket(
                    "**/minimidi/probe-hub/experiments",
                    lambda socket: simulated_socket(socket, int(w != 390)),
                )
            page.goto("http://127.0.0.1:8113/" + prefix)
            page.wait_for_function(
                'document.querySelector("#probe").innerText.includes("USB connected")',
                timeout=4000,
            )
            assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
            page.locator("[aria-controls=panelC]").click()
            assert page.locator("#pads button").count() == 40
            assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
            if w == 1390 or (w == 390 and not physical):
                exercise(page, physical, apc=w != 390)
            page.get_by_text("Findings", exact=True).click()
            page.locator("#entries").wait_for()
            page.locator("#study").wait_for(timeout=4000)
            assert page.evaluate("window.scrollY === 0")
            if w == 1390:
                page.reload()
                page.locator("#study").wait_for(timeout=4000)
                assert page.evaluate("window.scrollY === 0")
            for value, expected in [(16, "Would fill"), (128, "Above all")]:
                page.locator("#depth").fill(str(value))
                assert expected in page.locator("#margin").inner_text()
            assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
            assert not errors, errors
            print(w, "OK")
            page.close()
        browser.close()


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--physical", action="store_true")
    main(p.parse_args().physical)
