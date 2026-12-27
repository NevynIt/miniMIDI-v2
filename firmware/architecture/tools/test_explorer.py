#!/usr/bin/env python3
"""Offline interaction tests. Install playwright and its Chromium browser first.
Run from anywhere: python3 tools/test_explorer.py [--screenshots DIR]
No device access, audio, or external network requests are permitted.
"""
from pathlib import Path
import argparse
import shutil
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
SECTIONS = ['overview', 'memory', 'ring', 'linker', 'stream', 'deployment', 'timing', 'footprint']

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--screenshots', type=Path)
    args = parser.parse_args()
    if args.screenshots:
        args.screenshots.mkdir(parents=True, exist_ok=True)
    errors = []
    with sync_playwright() as pw:
        browser = pw.chromium.launch(headless=True, executable_path=shutil.which('chromium'), args=['--no-sandbox'])
        page = browser.new_page(viewport={'width': 1365, 'height': 1000})
        page.on('pageerror', lambda error: errors.append(str(error)))
        def intercept(route):
            errors.append('Unexpected network request: ' + route.request.url)
            route.abort()
        page.route('http://**/*', intercept)
        page.route('https://**/*', intercept)
        page.set_content((ROOT / 'explorer.html').read_text(encoding='utf-8'))
        page.wait_for_function('window.mmArchitectureDemo !== undefined')
        def section(name):
            page.locator('nav a[href="#' + name + '"]').click()
            page.locator('#' + name).wait_for(state='visible')
            assert page.locator('[data-page]:visible').count() == 1
        def slide(element, value):
            page.locator('#' + element).evaluate('(el, v) => {el.value=v; el.dispatchEvent(new Event("input", {bubbles:true}));}', str(value))
        section('memory')
        page.locator('#preset-compute').click()
        assert page.locator('#data-blocks').inner_text() == '4,096'
        assert page.locator('#native-units').inner_text() == '64'
        assert '40 KiB unassigned' in page.locator('#memory-free').inner_text()
        page.locator('#preset-base').click()
        assert page.locator('#data-blocks').inner_text() == '1,024'
        slide('shared', 384)
        assert 'over capacity' in page.locator('#memory-free').inner_text()
        page.locator('#preset-compute').click()
        section('ring')
        for n in [8, 16, 32]:
            page.select_option('#ring-size', str(n))
            assert page.locator('#ring-cells .cell').count() == n
            for _ in range(3):
                page.locator('#ring-next').click()
            assert page.locator('#ring-cells .current .marker').count() == 1
            for _ in range(n - 4):
                page.locator('#ring-next').click()
            assert page.locator('#ring-cells .marker').count() == 1
            page.locator('#ring-next').click()
            assert page.locator('#ring-cells .marker').count() == 0
        page.select_option('#ring-size', '16')
        section('linker')
        assert page.locator('#bound-address').inner_text() == '0x20010640'
        assert page.locator('#sample-address').inner_text() == '0x20010656'
        assert '40 06 01 20' in page.locator('#binding-detail').inner_text()
        page.select_option('#link-model', 'context')
        assert 'code image: unchanged' in page.locator('#binding-detail').inner_text()
        page.fill('#arena-base', 'not-an-address')
        assert 'Invalid base' in page.locator('#bound-address').inner_text()
        page.fill('#arena-base', '0x20020000')
        assert page.locator('#bound-address').inner_text() == '0x20020640'
        section('stream')
        assert page.evaluate('mmArchitectureDemo.simulate(16, 0).missing') == 0
        assert page.evaluate('mmArchitectureDemo.simulate(16, 32).missing') > 0
        assert page.evaluate('mmArchitectureDemo.simulate(128, 32).missing') == 0
        page.select_option('#stream-depth', '128')
        assert page.locator('#stream-missing').inner_text() == '0'
        page.select_option('#stream-depth', '16')
        assert page.locator('#stream-missing').inner_text() != '0'
        section('deployment')
        for i in range(6):
            assert 'TDM active' not in page.locator('#transport-state').inner_text()
            page.locator('#deploy-next').click()
        assert page.locator('#processors .state').all_text_contents() == ['RUNNING'] * 4
        assert 'TDM active' in page.locator('#transport-state').inner_text()
        page.select_option('#performance', 'looper')
        assert page.evaluate('mmArchitectureDemo.deploymentStage()') == 0
        section('timing')
        assert page.evaluate('mmArchitectureDemo.timing(60000,30000,10000,0,4).runRR')
        assert not page.evaluate('mmArchitectureDemo.timing(60000,30000,10000,15000,4).runRR')
        assert page.evaluate('mmArchitectureDemo.timing(60000,30000,10000,40000,4).miss')
        slide('timing-extra', 15000)
        assert 'RR deferred' in page.locator('#timing-outcome').inner_text()
        slide('timing-extra', 0)
        slide('timing-pb', 80000)
        assert 'Reject' in page.locator('#timing-admission').inner_text()
        slide('timing-pb', 60000)
        section('footprint')
        assert '87 KiB' in page.locator('#flash-free').inner_text()
        page.select_option('#asset-scenario', 'external')
        assert '1,709 KiB' in page.locator('#flash-free').inner_text()
        for width, height in [(1365, 1000), (390, 844), (320, 740)]:
            page.set_viewport_size({'width':width, 'height':height})
            for name in SECTIONS:
                section(name)
                assert page.evaluate('document.documentElement.scrollWidth <= innerWidth + 1'), (width, name, 'horizontal overflow')
                if args.screenshots and width != 320:
                    page.screenshot(path=str(args.screenshots / f'{name}-{width}.png'), full_page=True)
        page.evaluate("location.hash = 'missing'")
        page.locator('#overview').wait_for(state='visible')
        assert page.locator('#overview').is_visible()
        browser.close()
    assert not errors, errors
    print('PASS: offline models, interactions, ring wrap, linking, readiness, deployment and 8 views at 3 viewport widths')

if __name__ == '__main__':
    main()
