#!/usr/bin/env python3
"""Check this documentation bundle without network access (Python 3.10+).

Checks local links/anchors, Markdown fence balance, JSON syntax and illustrative
allocation arithmetic. It is not a complete Markdown parser, Mermaid renderer,
firmware validator or external-link availability checker.
"""
from __future__ import annotations
import argparse
import html
from html.parser import HTMLParser
import json
from pathlib import Path
import re
import tempfile
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]

class HTMLLinks(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.links: list[str] = []
        self.ids: set[str] = set()
    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        data = dict(attrs)
        if data.get('id'):
            self.ids.add(str(data['id']))
        if tag == 'a' and data.get('href'):
            self.links.append(str(data['href']))

def markdown_prose(text: str) -> str:
    lines: list[str] = []
    inside = False
    for line in text.splitlines():
        if line.lstrip().startswith('```'):
            inside = not inside
            continue
        if not inside:
            lines.append(line)
    if inside:
        raise ValueError('Unclosed triple-backtick code fence')
    return '\n'.join(lines)

def slug(text: str) -> str:
    text = re.sub(r'\[([^]]+)\]\([^)]*\)', r'\1', text)
    text = re.sub(r'<[^>]+>', '', text)
    text = html.unescape(text).lower().strip()
    return re.sub(r'\s', '-', re.sub(r'[^\w\s-]', '', text))

def references(path: Path) -> tuple[list[str], set[str]]:
    text = path.read_text(encoding='utf-8')
    parser = HTMLLinks()
    if path.suffix == '.md':
        text = markdown_prose(text)
        parser.feed(text)
        counts: dict[str, int] = {}
        for heading in re.findall(r'^#{1,6}\s+(.+?)\s*#*$', text, re.M):
            base = slug(heading)
            n = counts.get(base, 0)
            parser.ids.add(base if n == 0 else f'{base}-{n}')
            counts[base] = n + 1
        parser.links += re.findall(r'!?\[[^]]*\]\(([^\s)]+)\)', text)
    else:
        parser.feed(text)
    return parser.links, parser.ids

def check_links(root: Path) -> tuple[list[str], int]:
    paths = sorted([*root.rglob('*.md'), *root.rglob('*.html')])
    errors: list[str] = []
    cached: dict[Path, tuple[list[str], set[str]]] = {}
    count = 0
    for path in paths:
        try:
            cached[path.resolve()] = references(path)
        except (ValueError, OSError) as exc:
            errors.append(f'{path.name}: {exc}')
    for path in paths:
        for link in cached.get(path.resolve(), ([], set()))[0]:
            url = urlsplit(html.unescape(link))
            if url.scheme or url.netloc:
                continue
            count += 1
            destination = (path.parent / unquote(url.path)).resolve() if url.path else path.resolve()
            if destination.is_dir():
                destination /= 'README.md'
            if not destination.is_file():
                errors.append(f'{path.relative_to(root)}: missing {link}')
                continue
            if url.fragment:
                if destination not in cached:
                    cached[destination] = references(destination)
                if unquote(url.fragment) not in cached[destination][1]:
                    errors.append(f'{path.relative_to(root)}: missing anchor {link}')
    return errors, count

def check_examples(root: Path) -> None:
    for path in root.rglob('*.json'):
        json.loads(path.read_text(encoding='utf-8'))
    module = json.loads((root / 'examples/module-manifest.json').read_text())
    plan = json.loads((root / 'examples/performance-plan.json').read_text())
    layout = module['resident_layout']
    end = payload = 0
    for section in sorted(layout['sections'], key=lambda x: x['offset']):
        assert section['offset'] >= end, 'Overlapping module sections'
        assert section['offset'] % section['alignment'] == 0, 'Section alignment'
        end = section['offset'] + section['size_bytes']
        if section['initialization'] == 'copy':
            payload += section['size_bytes']
    assert end == layout['resident_bytes_before_unit_rounding'] == 1808
    assert payload == layout['copied_payload_bytes'] == 1408
    unit = layout['allocation_unit_bytes']
    assert (end + unit - 1) // unit == layout['allocation_units']
    regions = []
    for item in plan['memory'].values():
        if isinstance(item, dict):
            base = int(item['base'], 16)
            regions.append((base, base + item['size_bytes']))
    regions.sort()
    assert all(a[1] <= b[0] for a, b in zip(regions, regions[1:])), 'Overlapping example arenas'
    for instance in plan['modules']:
        arena = plan['memory']['native_pool']
        module_base = int(instance['base'], 16)
        pool_base = int(arena['base'], 16)
        assert module_base >= pool_base
        assert module_base + instance['allocation_units'] * arena['unit_bytes'] <= pool_base + arena['size_bytes']
        assert (module_base - pool_base) % arena['unit_bytes'] == 0
        for binding in instance['bindings'].values():
            data = plan['memory'][binding['arena']]
            offset = binding['block_id'] * data['block_bytes']
            assert int(binding['address'], 16) == int(data['base'], 16) + offset
            assert offset + binding['size_bytes'] <= data['size_bytes']
    zero = next(op for op in plan['loading_operations'] if op['op'] == 'zero_range')
    assert int(zero['destination'], 16) == int(plan['modules'][0]['base'], 16) + 1408
    assert zero['size_bytes'] == 400
    # Synthetic timing example: arithmetic, never a WCET qualification.
    timing = module['timing_contract']
    assert timing['profile']['frames_per_block'] == 32
    assert timing['profile']['qualification'] == 'not-run'
    schedule = plan['schedule']
    assert schedule['period_cycles'] == schedule['clock_hz'] * schedule['frames_per_block'] // schedule['sample_rate'] == 100000
    for core in schedule['cores']:
        assert sum(core[k] for k in ('per_block_reserved_cycles', 'round_robin_reserved_cycles',
                   'mandatory_service_and_irq_cycles', 'dispatch_and_margin_cycles')) <= schedule['period_cycles']
        assert sum(j['illustrative_inclusive_bound_cycles'] for j in core['per_block_jobs']) <= core['per_block_reserved_cycles']
    assert plan['runtime_policy']['per_block_memory'] == 'internal-sram-only'

    assert sum([513, 675, 188, 137, 93, 16]) == 1622
    assert 2048 - (1961 - 1622) == 1709

def self_test() -> None:
    assert slug('Crossing 1.5 footprint baseline') == 'crossing-15-footprint-baseline'
    assert slug('Prepare, ready, arm, play') == 'prepare-ready-arm-play'
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        (root / 'a.md').write_text('# Alpha\n[Beta](b.md#beta)\n[HTML](c.html#demo)\n')
        (root / 'b.md').write_text('# Beta\n<a id="explicit"></a>\n')
        (root / 'c.html').write_text('<section id="demo"><a href="b.md#explicit">B</a></section>')
        assert check_links(root) == ([], 3)
        (root / 'a.md').write_text('[Missing](b.md#no-such-anchor)\n[Absent](absent.md)')
        assert len(check_links(root)[0]) == 2
        (root / 'a.md').write_text('```cpp\nunfinished')
        assert any('Unclosed' in e for e in check_links(root)[0])
    print('PASS: checker self-tests')

def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=ROOT)
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return
    errors, count = check_links(args.root.resolve())
    try:
        check_examples(args.root.resolve())
    except (AssertionError, KeyError, ValueError, OSError) as exc:
        errors.append(f'Examples: {exc}')
    if errors:
        raise SystemExit('\n'.join(errors))
    print(f'PASS: {count} local references; JSON syntax and allocation arithmetic')

if __name__ == '__main__':
    main()
