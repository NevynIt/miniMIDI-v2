"""Check rendered audio before Chromium's muted output, on the lab and gallery paths."""

from pathlib import Path
import json
import runpy
import socket
from urllib.parse import urlsplit

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
SITE = ROOT / "build/site"
HOST = "http://" + socket.gethostbyname(socket.gethostname()) + ":8104/"
GALLERY = "http://gallery.test/miniMIDI-v2/"
HOME = "https://ai.dweomyr.it/minimidi"

# Keep the real Web Audio implementation. Tap the master bus without a speaker
# and fingerprint the rendered samples to catch unrelated or static previews.
METER = """
window.meter = {contexts:0, starts:0, stops:0, cuts:0};
const Native = window.AudioContext;
window.AudioContext = class extends Native {
  constructor(...args) { super(...args); meter.contexts++; meter.context=this; }
};
const connect = AudioNode.prototype.connect;
AudioNode.prototype.connect = function(to, ...args) {
  if (to === this.context.destination) {
    meter.bus = this;
    meter.probe = this.context.createAnalyser();
    connect.call(this, meter.probe);
  }
  return connect.call(this, to, ...args);
};
const disconnect = AudioNode.prototype.disconnect;
AudioNode.prototype.disconnect = function(...args) {
  if (this === meter.bus) meter.cuts++;
  return disconnect.apply(this, args);
};
const start = AudioBufferSourceNode.prototype.start, stop = AudioBufferSourceNode.prototype.stop;
AudioBufferSourceNode.prototype.start = function(...args) {
  const pcm = this.buffer.getChannelData(0);
  let hash = 0, peak = 0;
  for (const sample of pcm) {
    hash = Math.imul(hash ^ Math.round(32768 * sample), 16777619);
    peak = Math.max(peak, Math.abs(sample));
  }
  meter.starts++;
  meter.clip = {hash, peak, length:pcm.length};
  meter.pcm = pcm;
  meter.stereo = [];
  if (this.buffer.numberOfChannels === 2) {
    for (let ch = 0; ch < 2; ++ch) {
      let v = 0;
      for (const x of this.buffer.getChannelData(ch))
        v = Math.imul(v ^ Math.round(32768 * x), 16777619);
      meter.stereo.push((v >>> 0).toString(16).padStart(8, "0"));
    }
  }
  start.apply(this,args);
};
AudioBufferSourceNode.prototype.stop = function(...args) {
  meter.stops++;
  stop.apply(this,args);
};
"""


def enable(page):
    before = page.evaluate("[meter.contexts, meter.starts]")
    page.get_by_role("button", name="Enable sound", exact=True).press("Enter")
    assert page.get_by_role("button", name="Mute sound", pressed=True).count() == 1
    assert page.evaluate("[meter.contexts, meter.starts]") == before


def play(page, selector):
    before = page.evaluate("meter.starts")
    page.click(selector)
    assert page.evaluate("meter.starts") == before + 1, selector
    page.wait_for_function("meter.context.state === 'running'")
    clip = page.evaluate("meter.clip")
    assert 0.01 < clip["peak"] < 1 and 0 < clip["length"] <= 240000, (selector, clip)
    assert page.locator("button.playing").count() == 1
    return clip["hash"]


def audible(page):
    page.wait_for_function("""() => {
        const a = new Float32Array(meter.probe.fftSize);
        meter.probe.getFloatTimeDomainData(a);
        return a.some(x => Math.abs(x) > .001);
    }""")


def mute(page):
    audible(page)
    # Inspect the disconnect in the same JS task as the click.
    assert page.eval_on_selector("#sound", """button => {
        const {cuts, stops} = meter;
        button.click();
        return meter.cuts === cuts + 1 && meter.stops === stops + 1;
    }""")
    page.wait_for_function("meter.context.state === 'closed'")
    assert page.get_by_role("button", name="Enable sound", pressed=False).count() == 1
    assert page.locator(".playing").count() == 0


def silent_start(page):
    assert page.locator("header #sound").count() == 1
    assert page.inner_text("#sound") == "Enable sound"
    assert page.get_attribute("#sound", "aria-pressed") == "false"
    assert page.evaluate("meter.contexts === 0 && meter.starts === 0")
    assert page.evaluate("document.documentElement.scrollWidth <= innerWidth")


def preferences(page):
    def check(tab, on):
        label = "Mute sound" if on else "Enable sound"
        tab.get_by_role("button", name=label, pressed=on).wait_for(timeout=3000)
        assert tab.evaluate("localStorage.getItem('minimidi.sound')") == ("on" if on else "off")

    # A separate tab plays the other demo, then acts as a same-origin lab.
    peer = page.context.new_page()
    peer.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(HOST)
    assert page.evaluate("localStorage.getItem('minimidi.sound')") is None
    enable(page)
    check(page, True)
    peer.goto(HOST + "tape.html")
    check(peer, True)
    assert peer.evaluate("meter.contexts === 0 && meter.starts === 0")
    play(peer, "#q8-play")
    audible(peer)
    page.click("#sound")
    check(peer, False)
    assert peer.evaluate("meter.cuts === 1 && meter.stops === 1 && !document.querySelector('.playing')")
    enable(peer)
    check(page, True)
    assert page.evaluate("meter.starts === 0")
    play(page, "#example")
    audible(page)
    peer.click("#sound")
    check(page, False)
    assert page.evaluate("meter.cuts === 1 && meter.stops === 1 && !document.querySelector('.playing')")

    path = HOST + "minimidi/other-lab/"
    peer.route(path, lambda r: r.fulfill(body="Lab", content_type="text/html"))
    peer.goto(path)
    peer.evaluate("localStorage.setItem('minimidi.sound', 'on')")
    check(page, True)
    page.reload()
    check(page, True)
    assert page.evaluate("meter.starts === 0 && meter.contexts === 0")
    play(page, "#scope-text-play")
    page.evaluate("dispatchEvent(new PageTransitionEvent('pagehide', {persisted:true}))")
    check(page, True)
    assert page.evaluate("meter.cuts === 1 && meter.stops === 1")
    # Same-document writes do not fire storage events. Only pageshow can
    # refresh the setting here, as on return from the back/forward cache.
    for value in ("off", "on"):
        page.evaluate("""value => {
            localStorage.setItem('minimidi.sound', value);
            dispatchEvent(new PageTransitionEvent('pageshow', {persisted:true}));
        }""", value)
        check(page, value == "on")
        assert page.evaluate("meter.starts === 1")
    play(page, "#play")
    audible(page)
    peer.evaluate("localStorage.clear()")
    page.wait_for_function("meter.cuts === 2 && meter.stops === 2")
    peer.evaluate("localStorage.setItem('minimidi.sound', 'ON')")
    page.reload()
    silent_start(page)
    assert peer.evaluate("localStorage.getItem('minimidi.sound')") == "ON"
    peer.evaluate("localStorage.removeItem('minimidi.sound')")
    peer.close()
    print("Shared on/off, remote mute, reload, pageshow, cleared and invalid preferences OK")


def blocked_storage(page):
    for block in [
        "Object.defineProperty(window, 'localStorage', {get() { throw new DOMException('blocked'); }});",
        "Storage.prototype.setItem = () => { throw new DOMException('read-only'); };",
    ]:
        tab = page.context.new_page()
        tab.on("pageerror", lambda e: errors.append(str(e)))
        tab.add_init_script(block)
        tab.goto(HOST + "tape.html")
        silent_start(tab)
        enable(tab)
        play(tab, "#q8-play")
        mute(tab)
        tab.close()
    print("Blocked storage and failed saves allow local playback and mute")


def speaker(page):
    runs = json.loads((ROOT / "r97/results/replay.json").read_text())
    for name in ("panic", "band", "zeros", "late"):
        row = runs[name]
        page.locator(f'#speaker-cases [value="{name}"]').press("Enter")
        assert not page.locator(".playing").count()
        assert page.locator("#speaker-cases [aria-pressed=true]").get_attribute("value") == name
        for key in ("primes", "silence", "starved", "discarded"):
            assert int(page.inner_text("#speaker-" + key)) == row[key]
        fingerprint = play(page, "#speaker-story-play") & 0xFFFFFFFF
        assert fingerprint == row["hash"], (name, fingerprint)
        assert page.evaluate("meter.clip.length === 96000 && meter.clip.peak === 0.25")
        page.wait_for_selector("#speaker-head:visible")
    mute(page)
    assert page.locator("#speaker-head").is_hidden()
    enable(page)
    print("All four R97 speaker previews match native 96,000-sample fingerprints")


def rack(page):
    page.wait_for_selector("#rack-story-play")
    rows = (ROOT / "r120/results/listen.txt").read_text().splitlines()
    assert page.eval_on_selector_all("#rack-grid canvas", """els =>
        els.length === 7 && els.every((el,i) =>
          el.getBoundingClientRect().left > el.parentElement.getBoundingClientRect().left + 100 &&
          (!i || el.getBoundingClientRect().top > els[i-1].getBoundingClientRect().bottom))
    """)
    for row in rows:
        mode, invalid, missing, reverse, *stems = row.split()
        page.locator(f'#rack-faults [value="{mode}"]').press("Enter")
        assert page.locator("#rack-stats b").all_text_contents() == [
            invalid, missing+" ms", reverse+" ms"
        ]
        for n in range(7) if mode == "0" else [0]:
            page.locator(f'#rack-grid button[value="{n}"]').press("Enter")
            assert not page.locator(".playing").count()
            play(page, "#rack-story-play")
            assert page.evaluate("meter.stereo.join('/')") == stems[n]
    # Matrix changes stop the playing mix and select the outbound bridge.
    page.select_option("#rack-route", "1")
    assert not page.locator(".playing").count()
    play(page, "#rack-story-play")
    assert page.evaluate("meter.stereo") == list(reversed(stems[5].split("/")))
    page.wait_for_selector("#rack-head:visible")
    mute(page)
    assert page.locator("#rack-head").is_hidden()
    enable(page)
    print("R120 stereo stems, four failure comparisons, swap, mute and seven waveforms OK")


def wired(page):
    fingerprints = set()
    for trial, times in [
        (113, [2000, 700, 2000]), (112, [2000, 2000, 700]),
        (114, [700, 700, 700]), (115, [2000, 2000, 2000])
    ]:
        page.locator(f'#wire-tests [value="{trial}"]').press("Enter")
        assert not page.locator(".playing").count()
        assert page.locator("#wire-tracks output").all_text_contents() == [
            f"{n:,} ms" for n in times
        ]
        fingerprints.add(play(page, "#wire-story-play"))
        if trial == 114:
            assert page.evaluate("meter.pcm.slice(33600).every(x => x === 0)")
        if trial == 115:
            assert page.evaluate("meter.stereo.join('/')") == "5402daad/0142b68c"
    assert len(fingerprints) == 4
    mute(page)
    enable(page)
    print("R109 measured withdrawals, clock stop, restart and mute OK")


def bench(page, url):
    page.goto(url + "#r71")
    page.wait_for_selector("#lane-story-play")
    page.wait_for_selector("#rack-story-play")
    silent_start(page)
    assert page.locator(".preview button").count() == 15
    page.click("#scope-text-play")
    page.click("#play")
    silent_start(page)
    enable(page)
    play(page, "#play")
    mute(page)
    page.click("#reset")
    enable(page)
    play(page, "#example")
    page.click('[data-tap="0"]')
    play(page, "#slot-bits-play")
    assert page.inner_text("#play") == "Play"
    page.click("#slot-bits-play")
    assert not page.locator(".playing").count()
    speaker(page)
    rack(page)
    wired(page)
    for name, change in [
        ("slot-bits", '[aria-label="Remove channel from B"]'),
        ("slot-receivers", '#slot-select [value="32"]'),
        ("slot-pulses", "#slot-timing tr:first-child button"),
        ("group-detail", '#group-choices [value="32"]'),
        ("turn-story", "#turn-cases button:nth-child(3)"),
        ("turn-pull", "#turn-ends button:last-child"),
        ("up-caption", '[data-link="R73"]'),
        ("up-story", "#up-faults button:last-child"),
        ("rot-local", '[data-rot="g0"]'),
        ("scope-text", '[data-ticks="-6"]'),
        ("gate-story", '[data-take="perframe"]'),
        ("lane-story", "#lane-grid button:nth-child(6)"),
    ]:
        button = f"#{name}-play"
        original = play(page, button)
        page.click(change)
        assert not page.locator(".playing").count(), name
        assert original != play(page, button), name
        mute(page)
        enable(page)
    page.click("#sound")
    page.click("#lane-story-play")
    assert not page.locator(".playing").count()
    print("Muted start, user opt-in, rendered PCM, 15 responsive previews, stops and mute", url)


def tape(page):
    page.wait_for_selector("#q8-play")
    silent_start(page)
    page.click("#q8-play")
    silent_start(page)
    enable(page)
    a = play(page, "#q8-play")
    gap = "meter.pcm.slice(11*1920,29*1920).some(x => Math.abs(x) > .001)"
    assert not page.evaluate(gap)
    mute(page)
    page.click('[for="q32"]')
    enable(page)
    assert a != play(page, "#q8-play")
    assert page.evaluate(gap)
    mute(page)
    print("Tape queues, 18 missed windows and clean replay", page.url)


def navigation(page, url, target):
    for action in ("symbol", "wordmark", "Enter"):
        page.goto(url)
        link = page.get_by_role("link", name="miniMIDI Labs index")
        assert link.count() == 1
        assert link.evaluate("a => a.href") == target
        if action == "symbol":
            link.locator("svg").click()
        elif action == "wordmark":
            rect = link.bounding_box()
            link.click(position={"x": rect["width"] - 10, "y": rect["height"]/2})
        else:
            link.press("Enter")
        page.wait_for_url(target)
    print("Symbol, wordmark and Enter", url, target)


# Use the actual gallery converter with the lab's own assets only. Intercept
# the parent index at the proxy boundary and keep this test entirely local.
link_home = runpy.run_path(str(ROOT.parents[1] / "docs/showcase/navigation.py"))["link_home"]


def gallery(route):
    path = Path(urlsplit(route.request.url).path.removeprefix("/miniMIDI-v2/"))
    if not path.suffix:
        path /= "index.html"
    if path.suffix == ".html":
        body = link_home(path, (SITE / path.name).read_text())
        route.fulfill(body=body, content_type="text/html; charset=utf-8")
    else:
        route.fulfill(path=SITE / path.name)


with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio", "--no-proxy-server"])
    context = browser.new_context(viewport={"width": 1180, "height": 850})
    context.set_default_timeout(5000)
    context.add_init_script(METER)
    page = context.new_page()
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.route(GALLERY + "**", gallery)
    for home in (HOST + "minimidi", GALLERY, HOME):
        page.route(home, lambda route: route.fulfill(body="Experiment menu", content_type="text/html"))
    preferences(page)
    blocked_storage(page)
    bench(page, HOST)
    page.click(".r15-link")
    page.wait_for_url(HOST + "tape.html")
    tape(page)
    navigation(page, HOST + "#r109", HOST + "minimidi")
    navigation(page, HOST + "#r120", HOST + "minimidi")
    navigation(page, HOST + "#r97", HOST + "minimidi")
    navigation(page, HOST + "#r67", HOST + "minimidi")
    navigation(page, HOST + "tape.html", HOST + "minimidi")
    page.set_viewport_size({"width": 320, "height": 850})
    offline = (ROOT / "build/Switchback.html").as_uri()
    bench(page, offline)
    page.click(".r15-link")
    tape(page)
    assert page.get_attribute(".brand", "href") == HOME
    navigation(page, (ROOT / "r15/results/tape.html").as_uri(), HOME)
    for path in ("audio-buffers/#r81", "audio-buffers/tape.html", "audio-buffers/r15/results/tape.html"):
        navigation(page, GALLERY + path, GALLERY)
    assert not errors, errors
    browser.close()
