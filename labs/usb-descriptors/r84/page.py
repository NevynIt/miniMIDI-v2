"""Recheck the live lab with captured board replies, never with the bench."""

from collections import deque
import json
from trial import HOST, root, studio, url

results = root / "r84/results"
events = [
    json.loads(line) for line in (results / "events.jsonl").read_text().splitlines()
]
expected = json.loads((results / "summary.json").read_text())
wire = deque(e for e in events if e["kind"] not in ("ui", "uart"))
errors = []


def replay(action, text=None):
    if action == "dtr":
        return
    row = wire.popleft()
    assert row["kind"] == {"write": "send", "read": "reply"}.get(action, action), row
    if action == "write":
        assert text == row["text"], (text, row)
    if action == "read":
        return row["value"] + "\n"


with studio() as p:
    p.expose_function("bridge84", replay)
    p.add_init_script(HOST)
    p.on("pageerror", lambda e: errors.append(str(e)))
    p.goto(url + "#sessions", wait_until="domcontentloaded")
    get = p.locator
    assert get("#sessions-view").is_visible()
    assert get(".brand").get_attribute("href") == "/minimidi"
    assert not get("#connect").is_visible()
    assert get("#s84-picks button").count() == 3
    assert get("#s84-wave rect").count() == 3
    assert f"{expected['played']:,}" in get("#s84-take").inner_text()
    assert "Rev 4 " in get("#s84-caption").inner_text()
    assert get("[data-session=play]").is_disabled()
    for width in (1280, 1080, 1000, 950, 801, 800, 570, 390, 320):
        p.set_viewport_size({"width": width, "height": 920})
        extent = p.evaluate("document.documentElement.scrollWidth")
        assert extent <= width, (width, extent)
        if width in (1280, 390):
            p.screenshot(path=str(root / f"build/r84/page-{width}.png"), full_page=True)
    for i, w in enumerate(expected["windows"]):
        b = get("#s84-picks button").nth(i)
        b.click()
        assert b.get_attribute("aria-pressed") == "true"
        assert len(get("#s84-wave rect.selected").all()) == 1
        assert f"{w['frames']:,}" in get("#s84-caption").inner_text()
    p.set_viewport_size({"width": 1280, "height": 920})
    get("[data-page=timing]").click()
    assert get("#timing-view").is_visible()
    get("[data-page=sessions]").click()
    get("#s84-jump").click()
    get("#s84-controls summary").click()
    panel = get("#s84-controls")
    for e in events:
        if e["kind"] != "ui":
            continue
        action = e["action"]
        get("#s84-link" if action == "link" else f'[data-session="{action}"]').click()
        p.wait_for_function(
            "document.getElementById('s84-controls').getAttribute('aria-busy')==='false'"
        )
        reply = json.loads(panel.get_attribute("data-result"))
        assert reply == {
            k: v for k, v in e.items() if k not in ("kind", "us", "action")
        }, (action, reply)
        if reply.get("closed"):
            assert get("#s84-mode").inner_text() == "—"
            assert get("[data-session=start]").is_disabled()
        if reply.get("answer", "") and reply["answer"].startswith("busy"):
            assert "Busy" in get("#s84-response").inner_text()
    assert not wire and not errors, (len(wire), errors)
    print(
        "OK",
        url,
        "3 intervals, 320–1280 px, 9 widths, controls replayed",
        len(events),
        "events",
    )
