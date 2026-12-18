"""Pass the HTML fragment's serial requests to a real native player with a virtual clock."""
import json
from pathlib import Path
import subprocess
import sys
from playwright.sync_api import sync_playwright

build = Path('build')
bridge = subprocess.Popen([str(build/'score'), 'serve'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
log = []
def transmit(line):
    log.append(line)
    assert len(line.encode('ascii')) < 767
    bridge.stdin.write(line+'\n')
    bridge.stdin.flush()
    reply = bridge.stdout.readline().strip()
    if reply.startswith('{'):
        return json.loads(reply)
    return reply

stub = """window.Ensemble={
  active:'sequencer', status:null, report:t=>window.toast=t,
  onStatus:f=>window.publish=f,onPage:f=>window.go=f,
  send:async line=>{const r=await native(line);if(r==='ERR')throw Error('Rejected '+line);return r;}
};
window.refresh=(play=0,rec=0,song=1)=>publish({seq:[song,play,112,3,rec,125,0,0,0,0,0,190,0,0,1],
engine:[1,1,190,0],routes:[1,2,4,4,4,4,2,1,8,1]});"""
prefix = '<!doctype html><meta charset="utf-8"><style>body{width:95%;margin:auto;background:#f3f2ea}</style>'
if len(sys.argv)>1:
    shell=Path(sys.argv[1]).read_text()
    prefix=shell.split('<div id="home"')[0]
file = (build/'score-test.html').resolve()
file.write_text(prefix+'<script>'+stub+'</script><div class="view" id="sequencer">'+Path('ensemble/page.html').read_text()+'</div>')
errors=[]
try:
    with sync_playwright() as pw:
        browser=pw.chromium.launch(args=['--no-sandbox'])
        p=browser.new_page(viewport={'width':1160,'height':1000},offline=True)
        p.set_default_timeout(3000)
        p.expose_function('native',transmit)
        p.on('pageerror',lambda e: errors.append(e.stack))
        p.goto(file.as_uri())
        assert p.is_disabled('#sq-play')
        p.evaluate('refresh()')
        p.wait_for_function("document.querySelector('#sq-count').textContent.startsWith('125 /')")
        p.screenshot(path=build/'board-wide.png',full_page=True)
        p.click('#sq-play')
        p.evaluate('refresh(1)')
        p.click('[data-tr="1"] ~ [data-at="2"]')
        p.wait_for_function("document.querySelector('#sq-count').textContent.startsWith('126 /')")
        p.click('[data-tr="3"] ~ [data-at="3"]',modifiers=['Shift'])
        p.fill('#sq-repeat','3')
        p.click('#sq-write')
        p.wait_for_selector('#sq-hit',state='hidden')
        assert transmit('score step 3 0 3')['hit'][5]==3
        p.click('[data-tr="6"]')
        p.click('#sq-take')
        p.evaluate('refresh(1,6)')
        p.click('[data-note="62"]')
        p.evaluate('refresh(1,6)')
        p.wait_for_function("document.querySelector('#sq-passes button')")
        p.click('#sq-take')
        p.evaluate('refresh(1)')
        p.click('#sq-passes button')
        p.wait_for_selector('#sq-passes button[aria-pressed=false]')
        p.click('#sq-undo')
        p.wait_for_selector('#sq-passes button',state='detached')
        p.click('[data-send="scene 1"]')
        p.wait_for_function("document.querySelector('#sq-pending').textContent.includes('→ B')")
        assert transmit('tick 120000')=='OK'
        p.evaluate('refresh(1)')
        p.wait_for_function("document.querySelector('#sq-focus').textContent==='Pluck B'")
        p.set_viewport_size({'width':350,'height':800})
        p.wait_for_function("document.querySelectorAll('#sq-grid .pad').length===64")
        p.screenshot(path=build/'board-narrow.png',full_page=True)
        assert p.evaluate("document.body.scrollWidth<=350")
        p.click('#sq-next')
        p.wait_for_function("document.querySelector('#sq-range').textContent.startsWith('09')")
        p.evaluate("publish(null)")
        assert p.is_disabled('#sq-play')
        assert len(log)<60 and not errors, (errors,log)
        print('Ensemble page OK, native edit, readback, chord, pass mute/undo, scene, 350 px and disconnect')
        browser.close()
finally:
    print('Page errors',errors)
    bridge.stdin.close()
    bridge.wait(timeout=2)
