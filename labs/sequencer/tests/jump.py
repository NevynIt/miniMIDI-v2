"""Bundle the R03 test page. Exercise the buttons and measure its offline stereo render."""
from array import array
import base64
import math
from pathlib import Path
import wave
import sys

sys.path.insert(0, str(Path("tools").resolve()))
from sound_header import with_sound

folder = Path("build/r03").resolve()
folder.mkdir(exist_ok=True, parents=True)
page = Path("examples/jump.html")
html = with_sound(page.read_text())
for script in ("../build/engine.js", "../web/audio.js", "jump.js"):
    data = (page.parent / script).read_text().replace("</script>", r"<\/script>")
    html = html.replace(f'<script src="{script}"></script>', f"<script>{data}</script>")
bundle = folder / "jump.html"
bundle.write_text(html)
Path("dist").mkdir(exist_ok=True)
if "--build" in sys.argv:
    (Path("dist") / bundle.name).write_text(html)
    sys.exit()

from playwright.sync_api import sync_playwright

# Use the same receiver as the buttons. The extra half-second is a silence check.
render = """async name => {
  const cmds = Jump.paths[name];
  const duration = name === 'straight' ? 20 : 6;
  const offline = new OfflineAudioContext(2, 48000 * (duration + 0.5), 48000);
  const out = new Stage(offline);
  const core = await createSequencer();
  for (const command of [...Jump.score, 'play', ...cmds]) {
    const s = Jump.call(core, command);
    for (const row of s.out) out.send(row, row[0] / 48000);
    if (command === 'panic') out.silence(s.time[0] / 48000);
  }
  const wav = waveBlob(await offline.startRendering());
  return await new Promise(resolve => {
    const reader = new FileReader();
    reader.onload = () => resolve(reader.result.split(',')[1]);
    reader.readAsDataURL(wav);
  });
}"""


def rms(samples, start, end):
    section = samples[round(start * 48000):round(end * 48000)]
    return math.sqrt(sum(x * x for x in section) / len(section))


def measure(p, name, landing):
    path = folder / f"{name}.wav"
    path.write_bytes(base64.b64decode(p.evaluate(render, name)))
    with wave.open(str(path)) as clip:
        assert (clip.getnchannels(), clip.getframerate(), clip.getsampwidth()) == (2, 48000, 2)
        samples = array("h", clip.readframes(clip.getnframes()))
    assert max(map(abs, samples)) < 32767
    left, right = samples[::2], samples[1::2]
    levels = [rms(ch, landing + .65, landing + 2.7) for ch in [left, right]]
    before = max(rms(ch, landing + 3.65, landing + 3.95) for ch in [left, right])
    after = max(rms(ch, landing + 4.1, landing + 4.45) for ch in [left, right])
    assert after == 0
    print(f"{name} L/R RMS {levels[0]:.1f}/{levels[1]:.1f}, before/after Panic {before:.1f}/{after:.1f}")
    return (*levels, before)


errors = []
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--mute-audio", "--no-sandbox"])
    p = browser.new_page(viewport={"width": 1140, "height": 780}, offline=True)
    p.on("pageerror", lambda e: errors.append(e.stack))
    p.set_default_timeout(6000)
    p.goto(bundle.as_uri())
    p.wait_for_selector("#exact:enabled")
    assert p.locator("a").get_attribute("href") == "/minimidi"
    p.screenshot(path=folder / "idle.png", full_page=True)
    straight = measure(p, "straight", 16)
    exact = measure(p, "exact", 2)
    assert straight[1] > 2 * straight[0] and exact[0] > 2 * exact[1]
    assert exact[2] > max(50, 5 * straight[2])
    p.click("#exact")
    p.wait_for_function("state.time[1] >= Jump.target*Jump.step")
    assert p.inner_text("#held") == "Held" and p.inner_text("#route").startswith("A")
    assert p.locator("#bars .skip").count() == 7
    p.screenshot(path=folder / "playing.png", full_page=True)
    p.click("#bars button:nth-child(3)")
    p.wait_for_function("!stage.held")
    assert p.inner_text("#held") == "Off"
    p.click("#bars button:nth-child(4)")
    p.wait_for_function("stage.program === 1")
    p.click("#bars button:nth-child(7)")
    p.wait_for_function("stage.route === 1")
    # A real-time expression edit on the existing monitor input must also survive the jump.
    p.evaluate("send('in 3 6 182 11 73 0')")
    p.click("#bars button:nth-child(9)")
    assert p.inner_text("#program").endswith("Pluck") and p.inner_text("#route").startswith("B")
    assert p.inner_text("#level") == "73 / 127"
    p.click("#between")
    p.wait_for_function("state.time[1] >= Jump.target*Jump.step")
    assert p.inner_text("#held") == "Held" and p.inner_text("#level") == "112 / 127"
    p.click("#panic")
    assert p.inner_text("#held") == "Off" and p.is_disabled("#straight")
    assert p.evaluate("!state.time[3] && !state.voices.length && !state.due.length")
    stopped = p.evaluate("[state.time, state.stats[0]]")
    p.click("#resume")
    assert p.is_enabled("#straight") and p.evaluate("[state.time, state.stats[0]]") == stopped
    p.set_viewport_size({"width": 350, "height": 760})
    p.click("#straight")
    p.wait_for_function("stage.held === 1")
    p.screenshot(path=folder / "narrow.png", full_page=True)
    assert p.evaluate("document.body.scrollWidth <= 350")
    p.click("#panic")
    assert not errors, errors
    browser.close()
    print("R03 offline Chromium passed at 1140 px and 350 px")
