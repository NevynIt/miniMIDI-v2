"""Run the actual bundled file offline with a virtual serial wire to the native build."""
from pathlib import Path
import json
import subprocess
from playwright.sync_api import sync_playwright

root = Path("build")
player = subprocess.Popen([str(root/"performance"), "serve"], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, text=True)
log = []

def request(line):
    log.append(line)
    player.stdin.write(line+"\n")
    player.stdin.flush()
    reply = player.stdout.readline().strip()
    assert reply and len(reply) < 1024, (line, reply)
    return reply

wire = r"""
Object.defineProperty(navigator,'mediaDevices',{value:undefined});
window.Audio=function(){ return window.inputPlayer=document.createElement('audio'); };
Object.defineProperty(navigator,'serial',{value:{
  requestPort:async ({filters})=>{
    if (filters[0].usbProductId !== 0x4111 || filters[0].usbVendorId !== 0xcafe) throw Error('Wrong device');
    let rx;
    return {
      async open({baudRate}){if(baudRate!==115200)throw Error('rate')},
      async setSignals({dataTerminalReady}){if(!dataTerminalReady)throw Error("DTR")},
      async close(){},
      readable:new ReadableStream({start(c){rx=c}}),
      writable:new WritableStream({async write(data) {
        const line=new TextDecoder().decode(data);
        if(!/^@[ -~]{1,191}\n$/.test(line))throw Error('bad packet');
        const result=await native(line.slice(1,-1));
        const answer=new TextEncoder().encode(result+'\n');
        for(let i=0;i<answer.length;i+=13)rx.enqueue(answer.slice(i,i+13))
      }})
    }
  }
}});
"""
errors=[]
try:
    with sync_playwright() as pw:
        browser=pw.chromium.launch(args=['--no-sandbox','--mute-audio','--disable-audio-output'])
        p=browser.new_page(viewport={'width':1160,'height':1000}, offline=True)
        p.set_default_timeout(4500)
        p.expose_function('native', request)
        p.add_init_script(wire)
        p.on('pageerror', lambda e: errors.append(e.stack))
        p.on('dialog',lambda dialog:dialog.accept())
        p.goto((root/'START.HTM').resolve().as_uri())
        assert p.is_disabled('#sq-play')
        assert p.locator('header a[href="/minimidi"] svg').is_visible()
        assert p.evaluate('inputPlayer.muted && inputPlayer.paused')
        p.get_by_role('button',name='Enable sound').press('Enter')
        assert p.evaluate('!inputPlayer.muted && inputPlayer.paused')
        p.get_by_role('button',name='Mute sound').press('Space')
        assert p.evaluate('inputPlayer.muted && inputPlayer.paused')
        p.click('#connect')
        p.wait_for_selector('#sq-play:enabled')
        assert p.text_content('#section')=='Auto · Intro'
        assert request('tick 343200')=='OK'
        p.wait_for_function("document.querySelector('#pos').textContent.includes('04 / 16')")
        p.wait_for_selector('[data-tr="2"] ~ .here')
        p.screenshot(path=root/'night.png',full_page=True)
        assert p.inner_text('#sq-route')=='Keys + USB MIDI'
        p.click('[data-tr="1"] ~ [data-at="2"]')
        p.wait_for_function("document.querySelector('#sq-count').textContent==='126 / 1536 events'")
        assert json.loads(request('status'))['show'][0]==1
        p.keyboard.down('a')
        p.keyboard.down('g')
        p.wait_for_function("document.querySelectorAll('#sq-keys .down').length===2")
        p.keyboard.up('a')
        p.keyboard.up('g')
        p.click('#manual')
        p.wait_for_function("document.querySelector('#section').textContent.includes('Manual')")
        p.click('[data-send="scene 1"]')
        p.wait_for_function("document.querySelector('#sq-pending').textContent.includes('→ B')")
        request('tick 102864')
        p.wait_for_function("document.querySelector('#sq-focus').textContent==='Kick B'")
        p.click('[data-tr="6"]')
        p.click('#sq-take')
        p.wait_for_selector('#sq-take[aria-pressed=true]')
        p.locator('[data-note="67"]').hover()
        p.mouse.down()
        p.wait_for_function("document.querySelector('#sq-passes button')")
        request('tick 12000')
        p.mouse.up()
        p.click('#sq-take')
        p.wait_for_selector('#sq-take[aria-pressed=false]')
        assert all('key 1 '+str(key)+' 0' in log for key in [62,69,67])
        p.click('#sq-undo')
        p.wait_for_selector('#sq-passes button', state='detached')
        p.click('#restart')
        p.wait_for_function("document.querySelector('#section').textContent.includes('Auto')")
        p.set_viewport_size({'width':350,'height':790})
        p.wait_for_function("document.querySelectorAll('#sq-grid .pad').length===64")
        assert p.evaluate("document.body.scrollWidth <= 350")
        p.screenshot(path=root/'night-mobile.png',full_page=True)
        p.click('#connect')
        p.wait_for_selector('#sq-play:disabled')
        request('tick 240000')
        s=json.loads(request('status'))
        assert s['show'][0] and s['seq'][1] and s['seq'][3]>32
        p.click('#connect')
        p.wait_for_selector('#sq-play:enabled')
        p.click('#panic')
        p.wait_for_function("document.querySelector('#sq-now').textContent.includes('Stopped')")
        assert not errors, errors
        print('Night Train offline file OK, split serial lines, native 16-bar score, live edit, manual, scene, overdub, undo, reset, 350 px, disconnect, reconnect, panic.')
        browser.close()
finally:
    if errors:
        print(errors)
    player.stdin.close()
    player.wait(timeout=2)
