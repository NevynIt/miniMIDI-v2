"""Generate Markdown from references.json or validate both pages with --check."""
import argparse
import json
import re
from datetime import date
from pathlib import Path
from urllib.parse import urlsplit

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BASE = 'https://github.com/NevynIt/miniMIDI-v2/blob/'
KINDS = ('Design inspiration', 'Technical reference', 'Reused source code',
         'Adapted material', 'Redistributed asset')
CONTRACTS = [f'D{i:02}' for i in range(1, 13)] + ['D03R', 'D04R']


def validate(data):
    ids, urls = set(), set()
    required = set('id title author url revision recorded kind contribution license changes'.split())
    for item in data['sources']:
        if any(not isinstance(item.get(k), str) or not item[k].strip() for k in required):
            raise ValueError(f'Incomplete attribution {item.get("id")}')
        key, url = item['id'], item['url']
        if not re.fullmatch('[a-zA-Z0-9-]+', key) or key in ids or url in urls:
            raise ValueError(f'Duplicate or invalid source {key}')
        ids.add(key)
        urls.add(url)
        parsed = urlsplit(url)
        if parsed.scheme != 'https' or not parsed.hostname or re.search(r'[\s<>]', url):
            raise ValueError(f'Invalid URL for {key}')
        recorded = date.fromisoformat(item['recorded'])
        if item['consulted'] is not None and date.fromisoformat(item['consulted']) > recorded:
            raise ValueError(f'Invalid date for {key}')
        if item['kind'] not in KINDS or not data['licenses'].get(item['license']):
            raise ValueError(f'Missing reuse terms for {key}')
        if item['kind'] in KINDS[2:] and item['license'] == 'Upstream':
            raise ValueError(f'Unverified reuse for {key}')
        if url.startswith(BASE):
            rev, path = url[len(BASE):].split('/', 1)
            if (not re.fullmatch('[a-f0-9]{40}', rev) or rev != item['revision']
                    or not item['consulted'] or not (ROOT / path).is_file()
                    or not (ROOT / path).resolve().is_relative_to(ROOT)):
                raise ValueError(f'Invalid local source {key}')
    for item in data['sources']:
        uses = item['used_by']
        if not isinstance(uses, list) or not uses or set(uses) - ids - {'PLAN.md §11', 'PLAN.md §2'}:
            raise ValueError(f'Invalid usage for {item["id"]}')
    expected = {'license', 'terms', 'firmware', 'audit', 'tests', 'experience', 'circuit'}
    for key in CONTRACTS:
        expected.update(key + suffix for suffix in (
            '', '-examples', '-analysis', '-decisions', '-planner-1', '-planner-2',
            '-runtime-1', '-runtime-2'))
    for key in ('V01', 'V02', 'V03', 'V04', 'V08'):
        expected.update((key, key + '-demo'))
    expected.add('D09-player')
    for path in ROOT.glob('labs/contract-design/contracts/*/consumers/*/review.md'):
        expected.add(f'{path.parents[2].name}-consumer-{path.parent.name}')
    if expected - ids:
        raise ValueError(f'Missing research {sorted(expected - ids)}')
    campaign = ROOT / 'labs/contract-design'
    files = [HERE / 'PLAN.md', *campaign.glob('contracts/*/v1/analysis.md'),
             *campaign.glob('web/*/*.md'), *campaign.glob('experiments/*/README.md')]
    for path in files:
        for url in re.findall(r'\]\((https://[^)]+)\)', path.read_text()):
            if url not in urls and not url.startswith('https://ai.dweomyr.it/minimidi/contracts/'):
                raise ValueError(f'Missing citation {url}')


def render(data):
    refs = ['# References', 'This list comes from [the source registry](references.json). See [Credits](CREDITS.md) for reuse terms.',
            'Dates marked “recorded” refer to offline citations. Original consultation dates, where documented, remain in the linked research. Source IDs connect each citation to its context.']
    credits = ['# Credits', 'See [References](REFERENCES.md) for revisions and dates. The original Lua player remains in the D09 research archive. The Raise the echo demo includes a generated loader and WebAssembly. See the [Emscripten notices](web/emscripten-license.txt) for contributor credits and terms.',
               '## License inventory']
    for name, terms in data['licenses'].items():
        credits.append(f'**{name}** — {terms}')
    for kind in KINDS:
        group = [s for s in data['sources'] if s['kind'] == kind]
        if not group:
            continue
        credits.append('## ' + kind)
        lines = []
        for s in group:
            link = f'[{s["title"]}](<{s["url"]}>)'
            if s["changes"] != "None":
                link += " (" + s["changes"] + ")"
            lines.append(f'- {s["author"]} · {link} · {s["license"]} · {s["contribution"]}.')
        credits.append('\n'.join(lines))
    for s in data['sources']:
        when = 'consulted ' + s['consulted'] if s['consulted'] else 'recorded ' + s['recorded']
        uses = ', '.join(f'[{k}](#{k.lower()})' if not k.startswith('PLAN') else f'[{k}](PLAN.md)' for k in s['used_by'])
        refs.extend([f'## {s["id"]}', f'[{s["title"]}](<{s["url"]}>) · {s["author"]} · {s["revision"]} · {when}',
                     f'{s["contribution"]}. Used by {uses}.'])
    return {'REFERENCES.md': refs, 'CREDITS.md': credits}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    data = json.loads((HERE / 'references.json').read_text())
    validate(data)
    for name, parts in render(data).items():
        path = HERE / name
        output = '\n\n'.join(parts) + '\n'
        if args.check:
            if not path.exists() or path.read_text() != output:
                raise SystemExit(f'Stale {name}. Run python3 references.py')
        else:
            path.write_text(output)
    print(len(data['sources']), 'sources validated')


if __name__ == '__main__':
    main()
