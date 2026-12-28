"""Audit generated API fields against the pilot's single-line /// tags."""
from collections import Counter
from html.parser import HTMLParser
import json
from pathlib import Path
import re
import sys


class Articles(HTMLParser):
    def __init__(self):
        super().__init__()
        self.entries = {}
        self.entry = self.field = None

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == 'article':
            key = attrs['id']
            assert key not in self.entries, key
            self.entry = self.entries[key] = []
        if tag == 'p' and self.entry is not None:
            self.field = attrs.get('data-api')
            self.text = ''

    def handle_data(self, data):
        if self.entry is not None and hasattr(self, 'text'):
            self.text += data

    def handle_endtag(self, tag):
        if tag == 'article':
            self.entry = None
        if tag == 'p' and self.entry is not None:
            if self.field or self.text.startswith('Return value · ') or ' — ' in self.text:
                self.entry.append((self.field, self.text))
            del self.text
            self.field = None


def source_fields(row):
    # Independent of the XML join. Read the comment immediately above the
    # declaration, skipping the separate template line used by Track.
    for loc in row['locations']:
        lines = headers[loc['header']]
        end = loc['line'] - 1
        if end and lines[end-1].lstrip().startswith('template<'):
            end -= 1
        start = end
        while start and lines[start-1].lstrip().startswith('///'):
            start -= 1
        for line in lines[start:end]:
            tag = re.fullmatch(r'\s*/// @(param|tparam|return) (.+)', line)
            if not tag:
                continue
            kind, text = tag.groups()
            if kind == 'return':
                if not re.search(r'=\s*delete$', row['signature']):
                    yield 'returns', 'Return value · ' + text
            else:
                field = 'templates' if kind == 'tparam' else 'parameters'
                name, description = text.split(' ', 1)
                assert name in {p['name'] for p in row[field]}, row['id']
                yield field, name + ' — ' + description


model = json.loads(Path(sys.argv[1]).read_text())
headers = {h: Path('include',h).read_text().splitlines() for h in model['headers']}
html = Articles()
html.feed(Path('web/index.html').read_text())
rows = model['declarations']
assert {key for key in html.entries if '#' in key} == set(rows)
counts = Counter()
for key, row in rows.items():
    expected = list(source_fields(row))
    assert Counter(html.entries[key]) == Counter(expected), (key, html.entries[key], expected)
    counts.update(field for field, _ in expected)
    deleted = bool(re.search(r'=\s*delete$', row['signature']))
    assert deleted == row['deleted'], key
    if deleted:
        assert not row['returns'] and not row['hasResult'], key
    if not row['hasResult']:
        assert 'returns' not in row['missing'] and not any(
            d['returns'] for d in row['documentation']), key
print(len(rows), 'articles checked', dict(counts))
