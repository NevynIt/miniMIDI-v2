"""Run from configurator with the Labs server active. Simulate prefix removal locally."""
from pathlib import Path
from tempfile import TemporaryDirectory
from replay_browser import expand_workspace, open_workspace
from playwright.sync_api import sync_playwright
import os, re

BASE = os.environ.get('CONFIGURATOR_URL','http://127.0.0.1:8115/').rstrip('/')
mount = 'http://labs.test/minimidi/configurator/'
def proxy(route):
    url=route.request.url
    if url.startswith(mount):
        response=route.fetch(url=BASE+'/'+url[len(mount):])
        assert response.ok, url
        route.fulfill(response=response)
    elif url=='http://labs.test/minimidi':
        route.fulfill(content_type='text/html',body='<title>Labs</title>')
    else:
        raise AssertionError(url)
def save(p,selector,folder):
    with p.expect_download() as grab:
        p.locator(selector).click()
    dest=Path(folder)/grab.value.suggested_filename
    grab.value.save_as(dest)
    return dest
def load(p,selector,file):
    with p.expect_file_chooser() as grab:
        p.locator(selector).click()
    if selector == '#open':
        open_workspace(p, grab.value, file)
    else:
        grab.value.set_files(file)
def visit(b,narrow=False):
    p=b.new_page(viewport={'width':360 if narrow else 1360,'height':800},is_mobile=narrow,has_touch=narrow)
    p.on('pageerror', lambda e: errors.append(str(e)))
    p.route('**/*',proxy)
    p.set_default_timeout(4000)
    p.goto(mount+('index.html' if narrow else ''))
    p.wait_for_load_state('networkidle')
    expand_workspace(p)
    assert p.evaluate('document.documentElement.scrollWidth <= innerWidth')
    assert p.locator('.brand').get_attribute('href')=='/minimidi'
    return p
def check_home(p):
    p.locator('.brand').focus()
    p.keyboard.press('Enter')
    p.wait_for_url('http://labs.test/minimidi')
    p.close()
errors=[]
with sync_playwright() as pw, TemporaryDirectory() as folder:
    b=pw.chromium.launch()
    p=visit(b)
    p.locator('#parts button').filter(has_text='Raspberry Pi Pico').first.click()
    p.locator('#parts button').filter(has_text='OLED').click()
    source=p.locator('#source')
    original=source.input_value()
    assert 'fixed: 60' in original
    updated=original.replace('fixed: 60','fixed: 61').replace('revision: 1','revision: 2')
    source.fill(updated)
    assert '0x3d' in p.locator('#blocks').inner_text().lower()
    source.fill(updated+'\nbroken: [')
    assert source.get_attribute('aria-invalid')=='true'
    assert '0x3d' in p.locator('#blocks').inner_text().lower()
    broken=save(p,'#raw',folder)
    assert broken.read_text().endswith('broken: [')
    p.locator('#project').click()
    p.locator('#profile').click()
    assert source.input_value()==broken.read_text()
    source.fill(updated)
    p.locator('#name').fill('Rehearsal rig')
    p.locator('#name').press('Tab')
    p.locator('#project').click()
    assert 'Rehearsal rig' in source.input_value()
    design=save(p,'#save',folder)
    library=save(p,'#export',folder)
    assert 'revision: 2' in design.read_text()
    check_home(p)
    p=visit(b,True)
    p.on('dialog',lambda dialog: dialog.accept())
    load(p,'#open',design)
    p.get_by_text(re.compile('saved at revision 2')).first.wait_for()
    load(p,'#load',library)
    p.locator('#blocks').get_by_text(re.compile('0x3d',re.I)).first.wait_for()
    assert p.locator('#name').input_value()=='Rehearsal rig'
    assert 'saved at revision' not in p.locator('#checks').inner_text()
    assert p.evaluate('document.documentElement.scrollWidth <= innerWidth')
    p.locator('#parts button').filter(has_text='microSD').tap()
    assert p.locator('#blocks .block').count()==3
    check_home(p)
    p=visit(b)
    fixtures=Path('web/review/fixtures')
    load(p,'#open',fixtures/'desk.yaml')
    p.locator('#checks').get_by_text(re.compile('custom_sd')).wait_for()
    load(p,'#load',fixtures/'reader.yaml')
    p.locator('#checks').get_by_text(re.compile('custom_sd')).wait_for(state='hidden')
    load(p,'#load',fixtures/'panel.yaml')
    p.locator('#checks').get_by_text(re.compile('local revision 10')).wait_for()
    assert 'Solder bridge' in p.locator('#blocks').inner_text()
    before=p.locator('#blocks').inner_text()
    load(p,'#open',fixtures/'malformed.yaml')
    p.locator('#notice').get_by_text(re.compile('Check the file')).wait_for()
    assert p.locator('#blocks').inner_text()==before
    catalogue = '#library a[download]'
    assert p.locator(catalogue).get_attribute("href")=="./standard.zip"
    # Chromium downloads bypass request interception. Exercise the real asset server.
    p.unroute("**/*")
    p.goto(BASE+"/")
    expand_workspace(p)
    assert save(p,catalogue,folder).read_bytes()==Path('web/standard.zip').read_bytes()
    p.close()
    assert not errors, errors
    b.close()
    print('Nested desktop and mobile, diagram, YAML recovery, fresh session ZIP and design, touch and keyboard passed.')
