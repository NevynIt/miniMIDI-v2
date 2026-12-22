from playwright.sync_api import sync_playwright
from pathlib import Path
import sys
with sync_playwright() as pw:
 b=pw.chromium.launch(args=['--no-sandbox'])
 for path in sys.argv[1:] or ['live/','r101/','r135/','r94/','r85.html','set.html','map.html','surfaces.html']:
  p=b.new_page(viewport={'width':1050,'height':920})
  p.set_default_timeout(3700)
  errors=[]
  p.on('pageerror',lambda e: errors.append(str(e)))
  p.goto('http://127.0.0.1:8103/'+path)
  p.wait_for_timeout(650)
  try:
   ctl=p.locator('apc-key-25').first
   print(path,ctl.locator('.key[data-lights]').count(),ctl.locator('.key').first.get_attribute('data-lights'),errors[:2],flush=True)
   if path in ['live/','r101/','r135/']:
    def press(n):
     ctl.locator('[data-note="%s"]'%n).evaluate('b=>b.click()')
     p.wait_for_timeout(120)
    def colours():return ctl.locator('.key').evaluate_all("ks=>ks.map(k=>k.dataset.lights)")
    press(98);press(27);press(34)
    c=colours()
    print('pitch',len(set(c)),c[:4],flush=True)
    assert len(set(c))==12 and c[2]==c[14]=='#FFFF00'
    if path=='live/':ctl.screenshot(path='/tmp/led-live.png')
    press(32);print('kit',colours()[12:16],flush=True)
    assert colours()[12:15]==['#FF0000','#0055FF','#FFFF00']
    ctl.locator('.up').evaluate('b=>b.click()');print('up',colours()[0],errors[:1],flush=True)
   assert not errors and ctl.locator('.key[data-lights]').count()==25
  except Exception as e: print(str(e)[:110],errors[:2]);raise
  p.close()
 b.close()
