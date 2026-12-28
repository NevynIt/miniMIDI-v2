"""Read-only Chromium checks on the existing pilot origin."""
import json
from pathlib import Path
from playwright.sync_api import sync_playwright

base = 'http://127.0.0.1:8114/'
model = json.loads(Path('.work/l12/model.json').read_text())
sources = json.loads(Path('references.json').read_text())['sources']
with sync_playwright() as pw:
    browser = pw.chromium.launch(args=['--mute-audio'])
    for width in (320, 768, 1280):
        page = browser.new_page(viewport={'width': width, 'height': 800}, has_touch=width < 1000)
        page.set_default_timeout(5000)
        page.goto(base)
        assert page.evaluate("""keys => keys.every(k => document.getElementById(k)?.matches('article'))""",
                             list(model['declarations']))
        assert page.evaluate("""rows => rows.every(r => {
            const node = document.getElementById('ref-'+r.id)
            return node.querySelector('h2 a').getAttribute('href') === r.url &&
                   node.textContent.includes(r.author)
        })""", sources)
        assert page.locator('#annotated pre').text_content() == Path('include/minimidi/windows.hpp').read_text()
        assert page.evaluate("""() => [...document.querySelectorAll('main section')].every(s => {
            const hidden = s.hidden
            s.hidden = false
            const fits = document.documentElement.scrollWidth <= innerWidth
            s.hidden = hidden
            return fits
        })""")
        term = page.locator('#start .term').nth(1)
        if width < 1000:
            term.tap()
        else:
            term.focus()
            page.keyboard.press('Tab')
        page.wait_for_selector('#popup')
        pos = page.evaluate('scrollY')
        page.keyboard.press('Escape')
        assert page.evaluate('scrollY') == pos and term.evaluate('a=>a===document.activeElement')
        term.click()
        page.locator('#popup > a').click()
        page.wait_for_selector('#glossary article:target:visible')
        # Observe the actual signal after the gain node, leaving its destination connected.
        page.add_init_script("""{
          const connect = AudioNode.prototype.connect
          AudioNode.prototype.connect = function(dest,...args) {
            if (dest === this.context.destination) {
              window.meter = this.context.createAnalyser()
              connect.call(this, meter)
              window.peak = () => {
                const data = new Float32Array(meter.fftSize)
                meter.getFloatTimeDomainData(data)
                return Math.max(...data.map(Math.abs))
              }
            }
            return connect.call(this,dest,...args)
          }
        }""")
        page.goto(base+'demo/')
        page.wait_for_selector('#play:enabled')
        assert page.evaluate('!window.meter && document.documentElement.scrollWidth <= innerWidth')
        page.click('#play')
        page.wait_for_function('window.meter && peak() > .01')
        page.click('#mute')
        page.wait_for_timeout(200)
        page.wait_for_function('peak()<.00001')
        page.click('#mute')
        page.wait_for_function('peak()>.01')
        page.click('#stop')
        page.wait_for_timeout(200)
        assert page.evaluate('peak()') < .00001
        page.close()
        print(width, 'passed')
    browser.close()
