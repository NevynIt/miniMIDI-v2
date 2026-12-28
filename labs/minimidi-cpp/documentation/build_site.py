"""Generate web/index.html from the local inventory, glossary and credit registry."""
from html import escape as esc
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
from urllib.parse import quote

import api
import windows

os.chdir(api.ROOT)
if os.getenv('LIBCLANG_FILE'):
    api.cindex.Config.set_library_file(os.environ['LIBCLANG_FILE'])
for check in (['tests/glossary.py'], ['references.py', '--check']):
    subprocess.run([sys.executable, *check], check=True)
model = api.assemble()
windows.check(model)
rows = model['declarations']
headers = model['headers']
terms = {t['id']: t for t in json.loads(Path('documentation/glossary/entries.json').read_text())}
registry = json.loads(Path('references.json').read_text())
sources = {s['id']: s for s in registry['sources']}
web = Path('web')
with tarfile.open(web / 'miniMIDI.tar.gz') as package:
    for asset in ('starter/main.cpp', 'starter/CMakeLists.txt', 'LICENSE', 'provenance.json'):
        if Path(asset).read_bytes() != package.extractfile('miniMIDI/share/miniMIDI/'+asset).read():
            raise ValueError(f'Rebuild archive for {asset}')
    for name in headers:
        path = Path('include') / name
        if not path.read_bytes() == (web / path).read_bytes() == package.extractfile(f'miniMIDI/{path}').read():
            raise ValueError(f'Rebuild downloads for {path}')


def link(key, text, attrs=''):
    return f'<a href="#{quote(key)}"{attrs}>{esc(text)}</a>'


def term(key, label=None):
    item = terms[key]
    return link(key, label or item['name'], ' class="term"')


def listing(items):
    return '<ul>' + ''.join(f'<li>{item}</li>' for item in items) + '</ul>'


def header(name):
    return link(name, Path(name).name)


def declaration(key):
    return link(key, rows[key]['qualified'])


def credit(key):
    s = sources[key]
    return f'{link("ref-"+key, s["title"])} · {esc(s["author"])} · {esc(s["contribution"])}'


pages = {}
def page(key, title, body):
    pages[key] = (title, body)


downloads = '<a class="action" href="./miniMIDI.tar.gz" download>Download library + starter ↓</a>'
page('start', 'Getting started', f"""
<div class="hero"><small>miniMIDI / C++17</small><h2>Mix your first audio block</h2>
<p>Add two signals to a single {term('audio-sample')}, advance one {term('audio-block', 'audio block')}
and read the result from {term('memory-history')}. The starter prints the result without opening an audio device.</p>
{downloads} {link('minimidi/windows.hpp','Explore windows.hpp →')}</div>
<h2>Run the starter</h2><p>Use CMake 3.16 or later and a C++17 compiler. From the download directory in a POSIX shell, run</p>
<pre>tar xzf miniMIDI.tar.gz
prefix="$PWD/miniMIDI"
cmake -S "$prefix/share/miniMIDI/starter" -B first -DCMAKE_PREFIX_PATH="$prefix"
cmake --build first
./first/first_block</pre>
<p>Expect <code>Previous block, first sample = 32767</code>. The sum of 24,000 and 12,000 exceeds the signed 16-bit range, so the mixer applies {term('audio-saturation')}.</p>
<details><summary>Starter source</summary><pre>{esc(Path('starter/main.cpp').read_text())}</pre></details>
<p>{link("tutorials","Walk through the Windows tutorial")} · {windows.DEMO}</p>""")
page('concepts', 'Concepts', '<p>Choose a term to explore its meaning in context.</p>' +
     ''.join(f'<h2>{esc(c.title())}</h2><div class="grid">' +
             ''.join(f'<div>{term(k)}</div>' for k,t in terms.items() if t['context']==c) + '</div>'
             for c in sorted({t['context'] for t in terms.values()})))
page('headers', 'Library headers', '<div class="grid">' + ''.join(
    f'<div>{header(h)}<br>{len(set(v["declarations"]))} declarations</div>' for h,v in headers.items()) + '</div>')
coverage = model['coverage']
page('api', 'API reference', f"""<p>{len(rows)} Clang records including private members.
{len(coverage['clangOnly'])} lack XML matches. {len(coverage['unmatchedXml'])} XML records have no Clang match.
Windows includes source explanations for four Clang-only assertions. Other headers remain inventories.</p>""" +
     listing(declaration(k) for k in sorted(rows)))
page('architecture', 'Architecture', windows.diagrams(headers,header)+'<h2>All local includes</h2>' +
     listing(header(h)+' → '+(', '.join(map(header,v['includes'])) or 'No local includes') for h,v in headers.items()))
page('tutorials','Tutorials',windows.tutorial(term))
page('cookbook','Cookbook',listing(link('step-'+title,text) for title,text in
     [('Mix','Clip a sum safely'),('Borrow','Protect a delayed read'),('Replace','Recover from a failed replacement')]))
page('playground','Playground',windows.DEMO)
glossary = ''
for key,t in sorted(terms.items(), key=lambda pair: pair[1]['name'].casefold()):
    matches = []
    for name in t['apis']:
        found = [k for k,r in rows.items() if r['qualified']==name]
        if len(found)!=1:
            raise ValueError((key,name,found))
        matches.append(declaration(found[0]))
    title = t['name']+' · '+t['context']
    glossary += f'<article id="{key}" data-title="{esc(title)}"><h2>{esc(title)}</h2>'
    glossary += link(key,'Permanent link')
    glossary += f'<p class="preview">{esc(t["preview"])}</p><p>{esc(t["explanation"])}</p>'
    glossary += esc(' · '.join(t['aliases'])) + listing(map(esc,t['examples']))
    glossary += '<p class="related">Related terms · '+', '.join(link(i,terms[i]['name']+' ('+terms[i]['context']+')') for i in t['related'])+'</p>'
    glossary += listing(matches) + '<details><summary>Sources</summary>' + listing(
        esc(' · '.join(r.values())) for r in t['references']) + '</details></article>'
page('glossary','Glossary',glossary)
research = credits = ''
for key,s in sources.items():
    research += f'<article id="ref-{key}" data-title="{esc(s["title"])}"><h2><a href="{esc(s["url"])}">{esc(s["title"])}</a></h2>'
    research += link('ref-'+key,'Permanent link')+' · '
    research += esc(' · '.join([s['author'],s['kind'],s['contribution'],s['license']]))
    research += '<p>'+esc(f"Revision {s['revision'] or 'unspecified'} · Recorded {s['recorded']} · Consulted {s['consulted'] or 'unknown'} · Changes — {s['changes']}")+'</p>'
    research += 'Used by '+', '.join(link('ref-'+u,u) if u in sources else esc(u) for u in s['used_by'])+'</article>'
    credits += '<li>'+credit(key)+'</li>'
page('research','Research',research)
page('downloads','Downloads',downloads+'<p>Keep the headers together in <code>include/minimidi/</code>.</p>'+
     listing(f'<a href="./include/{h}" download>{h}</a>' for h in headers)+
     '<a href="../contracts/">Original contracts and playable examples</a>')
page('credits','Credits','<p>Shape an echo uses a generated Emscripten 3.1.64 loader and embedded WebAssembly. <a href="./emscripten-license.txt">Emscripten authors and license notices</a> · '+link('ref-plan-19','Toolchain reference')+'</p>'+listing(esc(k+' · '+v) for k,v in registry['licenses'].items())+
     '<pre>'+esc(Path('LICENSE').read_text())+'</pre><ul>'+credits+'</ul>')
nav = ''.join(link(k,v[0]) for k,v in pages.items())
windows.classes(page,rows,link,declaration,term)
for h,v in headers.items():
    body = f'<a href="./include/{h}" download>Download source ↓</a>'
    if h == windows.HEADER:
        body += '<p>'+windows.DEMO+' · '+link('tutorials','Windows tutorial')+'</p>'
        body += '<div class="grid">'+''.join('<div>'+link('class-'+n,n)+'</div>' for n in windows.CLASSES)+'</div>'
        body += '<details id="annotated"><summary>Annotated source</summary><pre>'+esc(Path('include',h).read_text())+'</pre></details>'
    if v['origin']:
        body += '<p>'+credit(v['origin'])+'</p>'
    body += '<p>Includes · '+(', '.join(map(header,v['includes'])) or 'No local headers')+'</p>'
    body += listing(declaration(k) for k in dict.fromkeys(v['declarations'])
                    if rows[k]['kind'] != 'NAMESPACE' and rows[k]['parent']
                    and rows[rows[k]['parent']]['kind'] == 'NAMESPACE')
    for key in dict.fromkeys(v['declarations']):
        r = rows[key]
        loc = next(l for l in r['locations'] if l['header']==h)
        if loc != r['locations'][0]:
            body += '<p>'+declaration(key)+'</p>'
            continue
        name = esc(r['qualified'])
        access = r['access'].lower() if r['access']!='INVALID' else ''
        body += f'<article id="{esc(key)}" data-title="{name}"><small>{access} {r["kind"].lower().replace("_"," ")} · line {loc["line"]}</small><h2>{name}</h2>'
        body += link(key,'Permanent link',' class="permalink"')
        body += '<pre>'+esc(r['signature'])+'</pre>'
        for doc in r['documentation']:
            body += esc(' '.join([doc['brief'],doc['detail']]))
            for group in ('templates','parameters'):
                for param,text in doc[group].items():
                    body += f'<p>{esc(param)} — {esc(text)}</p>'
            if doc['returns']:
                body += '<p>Returns '+esc(doc['returns'])+'</p>'
        if h == windows.HEADER:
            body += '<p>'+link('step-'+windows.lesson(r),'Checked example')
            for n in windows.CLASSES:
                if r['qualified'] == 'minimidi::'+n or r['qualified'].startswith('minimidi::'+n+'::'):
                    body += ' · '+link('class-'+n,n+' reference')
            body += '</p>'
            if key in coverage['clangOnly']:
                body += '<small>Clang assertion · source explanation</small>'
        if r['missing']:
            body += '<p>Pending · '+esc(', '.join(r['missing']))+'</p>'
        for label,items in [('Parent',[r['parent']] if r['parent'] else []),('Members',r['members']),('Dependencies',r['dependencies'])]:
            if items:
                body += f'<details><summary>{label} ({len(items)})</summary>'+listing(map(declaration,items))+'</details>'
        related = [link(i,t['name']+' ('+t['context']+')') for i,t in terms.items()
                   if r['qualified'] in t['apis']]
        if related:
            body += '<p>Glossary · '+', '.join(related)+'</p>'
        body += '</article>'
    page(h,Path(h).name,body)

content = '\n'.join(f'<section id="{k}"><h1>{title}</h1>{body}</section>' for k,(title,body) in pages.items())
content = content.replace('<article ', '\n<article ').replace('<li>', '\n<li>')
template = Path('documentation/layout.html').read_text()
(web/'index.html').write_text(template.replace('@nav',nav).replace('@content',content))
