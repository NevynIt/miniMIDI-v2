"""Touch navigation, audible lessons and transfer to the live editors."""

import os
from pathlib import Path
from urllib.parse import urljoin

from playwright.sync_api import expect, sync_playwright

base = os.environ.get("DSP_URL", "http://127.0.0.1:8101/")
url = urljoin(base, "guide.html")
errors = []
examples = Path(__file__).resolve().parents[1] / "examples"

with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--mute-audio", "--disable-audio-output"])
    page = browser.new_page(**pw.devices["Pixel 7"])
    page.set_default_timeout(5000)
    page.context.on("weberror", lambda e: errors.append(str(e.error)))
    page.add_init_script("""
        window.started = 0
        const RealAudio = window.Audio
        window.Audio = class extends RealAudio {
          constructor(url){
            super(url)
            this.addEventListener('playing', () => window.started++)
          }
        }
    """)
    el = page.locator
    page.goto(url)
    el("#soundToggle").tap()
    el('nav a[href="#assembly"]').tap()
    expect(el("#pitchHz")).to_have_text("220 Hz")
    expect(el("#pitchPath")).to_contain_text("R12 = 0.2")
    first = el("#tonePlot path").get_attribute("d")
    el("#pitchCC").fill("127")
    expect(el("#pitchHz")).to_have_text("880 Hz")
    assert el("#tonePlot path").get_attribute("d") != first
    el("#pitchReset").tap()
    expect(el("#pitchHz")).to_have_text("220 Hz")
    expect(el("#tonePlot path")).to_have_attribute("d", first)
    el("#hearTone").tap()
    page.wait_for_function("window.started === 1")
    el("#toneSource .sourceRows button").filter(has_text="next x").tap()
    expect(el("#toneNote .encoding a")).to_have_attribute("href", "#op-next")
    expect(el("#toneNote .encoding a")).to_be_in_viewport()
    el("#toneNote .encoding a").tap()
    expect(el("#mnemonic")).to_have_text("NEXT")
    el('#syntax a[href="#arg-phase"]').tap()
    expect(el("#arg-phase mark")).to_have_text("r0")
    expect(el("#arg-phase h4")).to_be_in_viewport()
    expect(el("#arg-phase .incorrect")).to_contain_text("next x, 0, r1")
    page.go_back()
    expect(el("#opcodes")).to_be_visible()
    page.go_back()
    expect(el("#assembly")).to_be_visible()
    el("#toneSource .sourceRows button").filter(has_text=".param pitch").tap()
    el('#toneNote a[href="#decl-param"]').tap()
    expect(el("#decl-param h4")).to_be_in_viewport()
    expect(el("#decl-param .fieldList dd")).to_have_count(8)
    el('#decl-param .seeAlso a[href="#arg-param"]').tap()
    expect(el("#arg-param mark")).to_have_text("pitch")
    el("#arg-param h4 a").tap()
    expect(el("#argIndex")).to_be_in_viewport()
    el('#argIndex a[href="#arg-controls"]').tap()
    expect(el("#arg-controls mark")).to_have_text("rise")
    el("#arg-controls summary").tap()
    expect(el("#arg-controls details pre")).to_contain_text(".param tail r15")
    el('#arg-controls .seeAlso a[href="#op-adsr"]').tap()
    expect(el("#syntax")).to_have_text("state, gate, controls")
    el('nav a[href="#assembly"]').tap()
    el('a[href="#line-syntax"]').tap()
    expect(el("#line-syntax")).to_be_in_viewport()
    el('a[href="#trouble"]').tap()
    expect(el("#trouble")).to_have_js_property("open", True)
    with page.expect_popup() as opened:
        el("#toneSource a").tap()
    bench = opened.value
    patch = (examples / "tone.dsp").read_text()
    expect(bench.locator("#sourceText")).to_have_value(patch)
    bench.locator("#sourceText").fill(patch.replace("220 hz", "440 hz", 1))
    bench.locator("#keep").uncheck()
    bench.locator("#apply").tap()
    expect(bench.locator("#value12")).to_contain_text("440")
    bench.close()

    el('nav a[href="#instruments"]').tap()
    first_voice = el("#voiceGrid .voiceCard").first
    expect(first_voice.locator(".rail strong")).to_have_text("G4")
    el("#events button").nth(3).tap()
    expect(first_voice).to_contain_text("Sustain")
    el("#policy").select_option("drop")
    expect(first_voice.locator(".rail strong")).to_have_text("C4")
    expect(first_voice).to_contain_text("Release")
    expect(first_voice.locator(".cells strong").last).to_have_text("0")
    el("#hearDuo").tap()
    page.wait_for_function("window.started === 2")
    el("#duoSource .sourceTabs button").filter(has_text="sample").tap()
    el("#duoSource .sourceRows button").filter(has_text="adsr level").tap()
    expect(el("#duoNote .encoding a")).to_have_attribute("href", "#op-adsr")
    expect(el("#duoNote .encoding code")).to_have_text("adsr r4, out, r12")
    expect(el("#duoNote .encoding a")).to_be_in_viewport()
    with page.expect_popup() as opened:
        el("#openDuo").tap()
    studio = opened.value
    source = (examples / "duo.rack").read_text().replace(" oldest ", " drop ")
    expect(studio.locator("#code")).to_have_value(source)
    expect(studio.locator("#instruments button")).to_have_count(2)
    studio.locator("#compose").tap()
    studio.locator("#code").fill(source.replace("Keys 2", "Keys 3"))
    studio.locator("#compile").tap()
    expect(studio.locator("#instruments button")).to_have_count(3)
    studio.close()

    page.goto(url + "?open=1#voice-code")
    expect(el("#duoSource .copySource")).to_be_enabled()
    expect(el("#voice-code")).to_be_in_viewport()
    el('#duoNote a[href="#decl-instrument"]').tap()
    expect(el("#decl-instrument h4")).to_be_in_viewport()
    expect(el("#decl-instrument")).to_contain_text("always")
    expect(el("#declIndex a")).to_have_count(20)
    expect(el("#argIndex a")).to_have_count(36)
    broken = page.evaluate(
        """() => [...document.querySelectorAll('.reference a')]
        .map(a=>a.hash.slice(1)).filter(id=>id.startsWith('op-') ?
        !document.querySelector('#tiles a[href="#'+id+'"]') : !document.getElementById(id))"""
    )
    assert not broken, broken
    # Follow every term through the same hash navigation used by the opcode atlas.
    page.set_viewport_size(dict(width=320, height=800))
    for term in el(".termIndex a").all():
        target = term.get_attribute("href")
        term.evaluate("el=>el.click()")
        expect(el(target)).to_be_visible()
        expect(term).to_have_attribute("aria-current", "true")
        assert page.evaluate(
            "document.documentElement.scrollWidth <= innerWidth"
        ), target
    page.goto(url + "#native")
    expect(el("#soundToggle")).to_have_attribute("aria-pressed", "true")
    expect(el("#hearFM")).to_be_enabled()
    played = page.evaluate("window.started")
    for route, carriers in [(5, 3), (32, 6), (1, 2)]:
        el(f'button[data-fm="{route}"]').tap()
        expect(el("#fmPaths > div")).to_have_count(carriers)
        expect(el("#fmCall")).to_have_text(f"native fm{route}, x, bell")
        el("#hearFM").tap()
        played += 1
        page.wait_for_function(f"window.started === {played}")
    with page.expect_popup() as opened:
        el("#openPrism").tap()
    prism = opened.value
    expect(prism.locator("#code")).to_have_value(
        (examples / "prism.rack").read_text().replace("native fm5,", "native fm1,")
    )
    prism.close()
    for chapter in ["assembly", "instruments", "midi", "studio", "opcodes", "tour", "format"]:
        el(f'nav a[href="#{chapter}"]').tap()
        expect(el("#" + chapter)).to_be_visible()
        el("#" + chapter + " details").evaluate_all("ds=>ds.forEach(d=>d.open=true)")
        for width in [320, 390, 768, 1280]:
            page.set_viewport_size(dict(width=width, height=820))
            assert page.evaluate(
                "document.documentElement.scrollWidth <= innerWidth"
            ), (chapter, width)
    expect(el(".guideError:visible")).to_have_count(0)
    assert not errors, errors
    browser.close()
    print(
        "Guide playback, policy comparison, linked editors, third voice and layouts passed"
    )
