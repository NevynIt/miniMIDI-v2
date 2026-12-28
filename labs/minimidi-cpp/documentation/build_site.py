"""Generate web/index.html from the local inventory, glossary and credit registry."""
from html import escape as esc
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
from urllib.parse import quote

from collections import Counter
from guides.render import render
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
    for asset in ('README.md', 'starter/main.cpp', 'starter/CMakeLists.txt', 'LICENSE', 'provenance.json'):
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


names = Counter(r['qualified'] for r in rows.values())


def label_for(row):
    name = row['qualified']
    if name in windows.TRACK_CONSTANTS:
        return name+' · '+windows.TRACK_CONSTANTS[name][0]
    return name if names[name] == 1 else name+' · '+row['signature']


def declaration(key):
    row = rows[key]
    short = row['qualified'].removeprefix('minimidi::')
    if short in windows.CLASSES:
        return link('class-'+short,row['qualified']+' guide')+' · '+link(key,'Declaration')
    return link(key, label_for(row))


def credit(key):
    s = sources[key]
    return f'{link("ref-"+key, s["title"])} · {esc(s["author"])} · {esc(s["contribution"])}'


pages = {}
def page(key, title, body):
    pages[key] = (title, body)


downloads = '<a class="action" href="./miniMIDI.tar.gz" download>Download miniMIDI.tar.gz</a>'
contexts = {'cpp':'C++', 'music':'Music', 'architecture':'System design',
            'memory':'Storage and access', 'audio':'Audio', 'scheduling':'Timing'}


def guide(key):
    return render(key, link, term, downloads)


def kind_label(kind):
    return {'CXX_METHOD':'method', 'FIELD_DECL':'data member',
            'STATIC_ASSERT':'compile-time check', 'UNEXPOSED_DECL':'variable template',
            'TYPE_ALIAS_DECL':'type alias', 'ENUM_CONSTANT_DECL':'enumerator'}.get(
                kind,kind.removesuffix('_DECL').lower().replace('_',' '))


def fields(row):
    constant = windows.TRACK_CONSTANTS.get(row['qualified'])
    body = '<p>'+esc(constant[1])+'</p>' if constant else ''
    for doc in row['documentation']:
        prose = ' '.join([doc['brief'],doc['detail']]).strip()
        if prose:
            body += '<p>'+esc(prose)+'</p>'
        for group in ('templates','parameters'):
            for item in row[group]:
                param = item['name']
                text = ' '.join(doc[group].get(param, '').split())
                if text:
                    body += f'<p data-api="{group}"><code>{esc(param)}</code> — {esc(text)}</p>'
        if row['hasResult'] and doc['returns']:
            body += '<p data-api="returns">Return value · '+esc(doc['returns'])+'</p>'
    return body


cards = '<div class="grid">'+''.join('<div>'+link('class-'+n,n)+'<br>'+label+'</div>'
    for n,label in zip(windows.CLASSES,['Mix two hits','Read back a previous hit',
                                       'Lend a block to a recorder','Check which take finished']))+'</div>'
intro,starter = guide('start').split(downloads)
hero, heading = intro.rsplit('<h2',1)
page('start','Getting started','<div class="hero"><small>miniMIDI / C++17</small>'+hero+
     windows.DEMO+' · '+link('class-Track','Explore Track')+'</div><h2'+heading+downloads+starter+
     '<details><summary>Read the starter source</summary><pre>'+esc(Path('starter/main.cpp').read_text())+
     '</pre></details><h2>Choose a class guide</h2>'+cards)
page('concepts','Concepts',guide('concepts')+
     ''.join(f'<h2>{label}</h2><div class="grid">' +
             ''.join(f'<div>{term(k)}</div>' for k,t in terms.items() if t['context']==c) + '</div>'
             for c,label in contexts.items()))
page('headers','Library headers',guide('headers')+'<div class="grid">'+''.join(
    f'<div>{header(h)}<br>'+('Guide and reference' if h==windows.HEADER else
    'Includes all modules' if h=='minimidi/minimidi.hpp' else 'Declaration inventory')+'</div>'
    for h in headers)+'</div>')
coverage = model['coverage']
page('api','API reference',guide('api')+cards+f"""<h2>Generated declarations</h2>
<p>When two operations share a name, compare their parameter lists. A declaration marked
<code>= delete</code> shows a call the compiler rejects. Only windows.hpp has a full reference.</p>
<details><summary>How we checked the inventory</summary>
<p>Clang identified {len(rows)} declarations and related records. Doxygen supplied no XML match for
{len(coverage['clangOnly'])} of them. We kept those entries and took the four Windows assertion
explanations directly from source. {len(coverage['unmatchedXml'])} XML entries have no matching Clang record.</p></details>"""+
     listing(declaration(k) for k in sorted(rows)))
page('architecture','Architecture',guide('architecture')+windows.diagrams(headers,header)+
     '<h2>Which local headers does each file include?</h2>'+
     listing(header(h)+' → '+(', '.join(map(header,v['includes'])) or 'No local includes') for h,v in headers.items()))
page('tutorials','Tutorials',windows.tutorial(guide,link))
page('cookbook','Cookbook',guide('cookbook')+listing(link('step-'+title,text) for title,text in
     [('Setup','Reserve space for eight blocks'),('Mix','Limit a peak'),('Advance','Read the previous block'),
      ('Borrow','Keep a borrowed block available'),('Replace','Recover from a failed replacement')]))
page('playground','Playground',guide('playground')+'<p>'+windows.DEMO+'</p>'+
     link('step-Advance','Follow a block as the C++ track advances'))
glossary = guide('glossary')
for key,t in sorted(terms.items(), key=lambda pair: pair[1]['name'].casefold()):
    matches = []
    for name in t['apis']:
        found = [k for k,r in rows.items() if r['qualified']==name]
        if len(found)!=1:
            raise ValueError((key,name,found))
        matches.append(declaration(found[0]))
    title = t['name']+' · '+contexts[t['context']]
    glossary += f'<article id="{key}" data-title="{esc(title)}"><h2>{esc(title)}</h2>'
    glossary += link(key,'Permanent link')
    glossary += f'<p class="preview">{esc(t["preview"])}</p><p>{esc(t["explanation"])}</p>'
    if t['aliases']:
        glossary += '<p>Also called · '+esc(' · '.join(t['aliases']))+'</p>'
    glossary += listing(map(esc,t['examples']))
    glossary += '<p class="related">Related terms · '+', '.join(link(i,terms[i]['name']+' ('+contexts[terms[i]['context']]+')') for i in t['related'])+'</p>'
    glossary += listing(matches) + '<details><summary>Sources</summary>' + listing(
        esc(' · '.join(r.values())) for r in t['references']) + '</details></article>'
page('glossary','Glossary',glossary)
research, credits = guide('research')+'<p>Choose a title to open the original source. External links need a network connection. Recorded tells you when we added the citation. Consulted tells you when someone read the source, if that date is known.</p>', ''
for key,s in sources.items():
    research += f'<article id="ref-{key}" data-title="{esc(s["title"])}"><h2><a href="{esc(s["url"])}">{esc(s["title"])}</a></h2>'
    research += link('ref-'+key,'Permanent link')+' · '
    research += esc(' · '.join([s['author'],s['kind'],s['contribution'],s['license']]))
    research += '<p>'+esc(f"Revision {s['revision'] or 'unspecified'} · Recorded {s['recorded']} · Consulted {s['consulted'] or 'unknown'} · Changes — {s['changes']}")+'</p>'
    research += 'Used by '+', '.join(link('ref-'+u,u) if u in sources else esc(u) for u in s['used_by'])+'</article>'
    credits += '<li>'+credit(key)+'</li>'
page('research','Research',research)
page('downloads','Downloads',guide('downloads')+downloads+' '+link('start-run-the-starter','Run the starter')+
     '<h2>Rebuild the echo demo</h2><p><a href="./demo/windows-demo.zip" download>Download the demo source (.zip)</a>. Extract the ZIP and open <code>examples/windows-demo/README.md</code> for the Emscripten 3.1.64 build instructions.</p>'+
     '<h2>Individual headers</h2><p>For the tutorial commands, save <code>windows.hpp</code> in <code>miniMIDI/include/minimidi/</code>. Keep the full set together there if you use the other modules.</p>'+
     listing(f'<a href="./include/{h}" download>{h}</a>' for h in headers)+
     '<a href="../contracts/">Original contracts and playable examples</a>')
page('credits','Credits',guide('credits')+'<p>We used Emscripten 3.1.64 to compile the C++ examples into WebAssembly. Your browser runs that code when you open Raise the echo. <a href="./emscripten-license.txt">Emscripten authors and license notices</a> · '+link('ref-plan-19','Toolchain reference')+'</p>'+listing(esc(k+' · '+v) for k,v in registry['licenses'].items())+
     '<pre>'+esc(Path('LICENSE').read_text())+'</pre><ul>'+credits+'</ul>')
order = ['start','playground','concepts','tutorials','cookbook','architecture',
         'headers','api','glossary','downloads','research','credits']
nav = ''.join(link(k,pages[k][0]) + (link('class-Track','Track guide') if k=='concepts' else '') for k in order)
windows.classes(page,rows,link,guide,fields)
for h,v in headers.items():
    body = f'<a href="./include/{h}" download>Download source ↓</a>'
    if h == windows.HEADER:
        body = guide(h)+cards+'<p>'+body+'</p>'
        body += '<p>'+windows.DEMO+' · '+link('tutorials','Windows tutorial')+'</p>'
        body += '<h2>Generated C++ reference</h2>'
        body += '<details id="annotated"><summary>Annotated source</summary><pre>'+esc(Path('include',h).read_text())+'</pre></details>'
    elif h != 'minimidi/minimidi.hpp':
        body += '<p>Declaration inventory only. The '+link(windows.HEADER,'Windows guide')+' shows how to use audio blocks.</p>'
    if v['origin']:
        body += '<p>'+credit(v['origin'])+'</p>'
    body += '<p>Local includes · '+(', '.join(map(header,v['includes'])) or 'No local headers')+'</p>'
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
        body += f'<article id="{esc(key)}" data-qualified="{name}" data-title="{esc(label_for(r))}"><small>{access} {kind_label(r["kind"])} · {Path(h).name} line {loc["line"]}</small><h2>{name}</h2>'
        body += link(key,'Permanent link',' class="permalink"')
        body += '<pre>'+esc(r['signature'])+'</pre>'
        if h != windows.HEADER:
            body += '<p>Declaration inventory only. Missing details give no guarantee about how to use this operation or type.</p>'
        elif r['name'] in ('borrow','receive','advance'):
            body += '<p>'+link('history','See when block 8 needs slot 0')+'</p>'
        body += fields(r)
        if h == windows.HEADER:
            body += '<p>'+link('step-'+windows.lesson(r),'Checked example')
            for n in windows.CLASSES:
                if r['qualified'] == 'minimidi::'+n or r['qualified'].startswith('minimidi::'+n+'::'):
                    body += ' · '+link('class-'+n,n+' guide')
            body += '</p>'
            if key in coverage['clangOnly']:
                body += '<small>Explanation from the header comment</small>'
        if r['missing']:
            pending = {'prose':'explanation', 'parameters':'parameters', 'templates':'template parameters',
                       'returns':'returns', 'xml':'Doxygen match'}
            gaps = dict.fromkeys(pending[x.split('/')[0]] for x in r['missing'])
            body += '<p>Details still to document · '+', '.join(gaps)+'</p>'
        for label,items in [('Parent',[r['parent']] if r['parent'] else []),('Members',r['members']),('Dependencies',r['dependencies'])]:
            if items:
                body += f'<details><summary>{label} ({len(items)})</summary>'+listing(map(declaration,items))+'</details>'
        related = [link(i,t['name']+' ('+contexts[t['context']]+')') for i,t in terms.items()
                   if r['qualified'] in t['apis']]
        if related:
            body += '<p>Glossary · '+', '.join(related)+'</p>'
        body += '</article>'
    page(h,Path(h).name,body)

content = '\n'.join(f'<section id="{k}"><h1>{esc(title)}</h1>{body}</section>' for k,(title,body) in pages.items())
content = content.replace('<article ', '\n<article ').replace('<li>', '\n<li>')
template = Path('documentation/layout.html').read_text()
(web/'index.html').write_text(template.replace('@nav',nav).replace('@content',content))
