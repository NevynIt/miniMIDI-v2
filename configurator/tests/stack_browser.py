"""Replay against the local Labs URL with the same inputs on desktop and phone."""
import os, re
from pathlib import Path
from tempfile import TemporaryDirectory
from playwright.sync_api import sync_playwright, expect
from replay_browser import Rig


def run(r):
    r.hit('#builder > summary')
    r.loc('#stack-base').select_option('baseTwo')
    for bay, parts in enumerate([['processing', 'ui'], ['audio', 'led']]):
        for n, part in enumerate(parts):
            r.loc(f'#bay-{bay}-{n}').select_option(part)
    expect(r.loc('#stack-build')).to_be_enabled()
    r.hit('#stack-bays button[aria-label="Top 2 layer 1 parts"]')
    expect(r.loc('#inventory select').first).to_have_value('codec')
    r.loc('#inventory input').fill('TLV320')
    expect(r.loc('#inventory')).to_contain_text('TLV320AIC3101')
    r.hit('#internals > summary')
    r.hit('#stack-build')
    r.expand()
    r.hit('#builder > summary')
    expect(r.loc('#blocks')).to_contain_text('Processing')
    expect(r.loc('#handoff')).to_contain_text('GP20/GP21')
    expect(r.loc('#handoff')).to_contain_text('GP27')
    r.check()
    path = r.save('assembled')
    r.loc('#stack-base').select_option('compact')
    r.loc('#bay-1-0').select_option('spacer')
    r.loc('#bay-1-1').select_option('audio')
    r.loc('#bay-1-2').select_option('audio')
    r.loc('#bay-1-3').select_option('ui')
    r.hit('#stack-build')
    expect(r.loc('#blocks')).to_contain_text('Bottom · 4 · UI')
    expect(r.loc('#source')).to_have_value(re.compile('.*spacer.*',re.S))
    r.check()
    r.load('#open', path)
    expect(r.loc('#blocks')).to_contain_text('Processing')
    r.hit('#builder > summary')
    r.hit('#stack-restore')
    expect(r.loc('#stack-base')).to_have_value('baseTwo')
    expect(r.loc('#bay-0-0')).to_have_value('processing')
    expect(r.loc('#bay-1-1')).to_have_value('led')
    r.check()


with sync_playwright() as pw, TemporaryDirectory() as tmp:
    browser = pw.chromium.launch()
    for touch in (False, True):
        rig = Rig(browser, os.environ['CONFIGURATOR_URL'], touch, Path(tmp))
        run(rig)
        rig.p.close()
        print('PASS', 'touch' if touch else 'desktop', 'stack, inventory, file and layout recall')
