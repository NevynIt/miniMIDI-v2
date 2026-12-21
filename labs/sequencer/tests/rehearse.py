"""Exercise the real offline AudioWorklet. Measure its signal before the listener's output."""
from pathlib import Path
from playwright.sync_api import sync_playwright

errors = []
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=["--no-sandbox","--mute-audio"])
    p = browser.new_page(viewport={"width":1160,"height":1080}, offline=True)
    p.on("pageerror", lambda e: errors.append(e.stack))
    p.on("console", lambda m: print(m.text[:160]) if m.type == 'error' else None)
    p.set_default_timeout(6500)
    p.add_init_script("""
    const original = AudioContext.prototype.createGain;
    AudioContext.prototype.createGain = function(){
      const gain = original.call(this);
      window.meter = this.createAnalyser();
      gain.connect(meter);
      return gain;
    };
    window.peak = () => {
      if(!window.meter) return 0;
      const data = new Float32Array(meter.fftSize);
      meter.getFloatTimeDomainData(data);
      return Math.max(...data);
    };
    """)
    p.goto((Path('dist')/'night-train.html').resolve().as_uri())
    assert p.is_disabled('#sq-play') and p.text_content('#connect') == 'Start show'
    p.click('#sound')
    p.click('#connect')
    try:
        p.wait_for_function("peak()>.01 && window.Ensemble.status?.seq[3]>1")
        p.click('[data-tr="1"] ~ [data-at="2"]')
        p.wait_for_function("Ensemble.status.seq[5]===126")
        p.click('#sound')
        p.wait_for_function("peak()===0")
        p.click('#sound')
        p.wait_for_function("peak()>.01")
        p.wait_for_function("Ensemble.status.seq[3]>=33")
        p.click('[data-tr="6"]')
        p.wait_for_function("document.querySelector('#sq-focus').textContent==='Pluck A'")
        p.screenshot(path='build/rehearsal.png',full_page=True)
        p.click('#sq-take')
        p.wait_for_function("!Ensemble.status.show[0] && Ensemble.status.seq[4]===6")
        p.keyboard.down('d')
        p.wait_for_timeout(120)
        p.keyboard.up('d')
        p.click('#sq-take')
        p.wait_for_selector('#sq-undo:enabled')
        p.click('#sq-undo')
        p.wait_for_selector('#sq-passes button',state='detached')
        p.click('#panic')
        p.wait_for_function("!Ensemble.status.seq[1] && peak()===0")
        assert not errors, errors
        print("Offline rehearsal passed with live AudioWorklet output, manual takeover, mute, resume, overdub, undo and silence on panic.")
    finally:
        if errors or p.text_content('#notice'):
            print(errors,p.text_content('#notice'))
        browser.close()
