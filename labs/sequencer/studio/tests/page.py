"""Offline Studio sequencer fragment, real header-only controller and native reduced player."""
import json
from pathlib import Path
import subprocess
import sys
from playwright.sync_api import sync_playwright

dest=Path("build/studio").resolve()
shell=Path(sys.argv[1]).read_text()
css=shell.split("</head>")[0]
wire=subprocess.Popen([dest/"wire"],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
errors=[]
commands=[]

def native(line):
    commands.append(line)
    assert len(line.encode("ascii"))<767
    wire.stdin.write(line+"\n")
    wire.stdin.flush()
    reply=wire.stdout.readline().strip()
    assert 0<len(reply)<1024
    return json.loads(reply) if reply[0]=='{' else reply

stub="""window.Ensemble={
  active:'sequencer', status:null,
  onStatus:fn=>window.update=fn, onPage:fn=>window.move=fn,
  register:(name,save,load)=>{window.view={name,save,load}},
  report:text=>window.notice=text,
  send:async line=>{const r=await native(line);if(r==='ERR')throw Error('Rejected '+line);return r}
};
window.refresh=async (routes=[33,34,4,4,4,4,2,1,2,1,10])=>{
  const real=await native('status');
  Ensemble.status={...real,engine:[1,1,0,0],routes,rack:[0,2,3]};
  update(Ensemble.status)
};
window.addEventListener('hashchange',()=>{Ensemble.active=location.hash.slice(1);move(Ensemble.active)});
"""
file=dest/"fragment.html"
file.write_text(css+'</head><body><script>'+stub+'</script><div class="view" id="sequencer">'+
                Path("studio/page.html").read_text()+'</div></body></html>')

try:
    with sync_playwright() as pw:
        browser=pw.chromium.launch(args=["--no-sandbox"])
        p=browser.new_page(viewport={"width":1160,"height":1080},offline=True)
        p.on("pageerror",lambda e: errors.append(e.stack))
        p.on("dialog",lambda dialog:dialog.accept())
        p.expose_function("native",native)
        p.set_default_timeout(4000)
        p.goto(file.as_uri()+"#sequencer")
        assert p.is_disabled("#sq-train")
        p.evaluate("refresh()")
        p.wait_for_selector("#sq-train:enabled")
        assert p.text_content("#sq-source")=="Keys A + Keys B"
        p.click("#sq-train")
        p.wait_for_function("native('status').then(s=>s.show[0]===2)")
        assert native("tick 6200")=="OK"
        p.evaluate("refresh()")
        p.wait_for_function("document.querySelector('#sq-section').textContent.includes('Bar 03')")
        p.wait_for_selector('[data-tr="2"] ~ .here')
        p.screenshot(path=dest/"wide.png",full_page=True)
        assert p.locator("#sq-bars .current").count()==1
        p.click('[data-tr="1"] ~ [data-at="2"]')
        p.wait_for_function("document.querySelector('#sq-count').textContent.startsWith('126 /')")
        p.click('[data-tr="3"] ~ [data-at="3"]',modifiers=["Shift"])
        p.fill("#sq-repeat","3")
        p.click("#sq-write")
        p.wait_for_selector("#sq-hit",state="hidden")
        assert native('score step 3 0 3')['hit'][5]==3 and native("status")["show"][1]
        p.click("#sq-lead")
        p.evaluate("refresh()")
        p.wait_for_selector("#sq-lead:disabled")
        p.click('[data-send="scene 1"]')
        p.wait_for_function("document.querySelector('#sq-pending').textContent.includes('→ B')")
        assert native("tick 600")=="OK"
        p.evaluate("refresh()")
        p.wait_for_function("document.querySelector('#sq-focus').textContent==='Hats B'")
        p.click('[data-tr="6"]')
        p.click('#sq-take')
        p.evaluate("refresh()")
        p.wait_for_selector("#sq-take[aria-pressed=true]")
        p.select_option('#sq-port','2')
        p.locator('[data-note="67"]').hover()
        p.mouse.down()
        p.wait_for_function("native('status').then(s=>s.seq[5]===127)")
        p.select_option('#sq-port','1')
        native("tick 160")
        p.mouse.up()
        p.wait_for_function("native('status').then(s=>s.seq[5]===128)")
        assert "key 2 67 103" in commands and "key 2 67 0" in commands
        p.click('#sq-take')
        p.evaluate("refresh()")
        p.wait_for_selector("#sq-undo:enabled")
        assert native('save')=='OK'
        p.click('#sq-undo')
        p.wait_for_selector('#sq-passes button',state='detached')
        assert native('recall')=='OK'
        p.evaluate('refresh([64,34,4,4,4,4,2,65,2,1,160])')
        p.wait_for_selector('#sq-passes button')
        assert p.text_content('#sq-source')=='Keys B + MIDI processor'
        assert p.text_content('#sq-arpin').endswith('MIDI processor')
        assert p.text_content('#sq-route')=='Synth A + MIDI processor'
        assert p.evaluate("view.name==='sequencer' && view.save().track===6")
        p.set_viewport_size({"width":350,"height":810})
        p.wait_for_function("document.querySelectorAll('#sq-grid .pad').length===64")
        p.screenshot(path=dest/"narrow.png",full_page=True)
        assert p.evaluate("document.body.scrollWidth <= 350")
        p.click('#sq-next')
        p.wait_for_function("document.querySelector('#sq-range').textContent.startsWith('09')")
        p.click("a[href='#patchbay']")
        p.wait_for_function("Ensemble.active==='patchbay'")
        count=len(commands)
        p.evaluate('refresh()')
        assert commands[count:]==['status']
        assert not any(c.startswith("wire ") for c in commands)
        p.evaluate("update(null)")
        assert p.is_disabled('#sq-play')
        assert not errors,errors
        print("Studio UI passed: live preset, 16-bar position, edit, manual, scene, key port, take, recall, routes, 350 px, Patchbay and disconnect")
        browser.close()
finally:
    if errors: print(errors)
    wire.stdin.close()
    wire.wait(timeout=3)
