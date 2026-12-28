"""Checked lesson and class pages for the first header."""
from html import escape
from pathlib import Path
import re
import subprocess
import tempfile
from zipfile import ZipFile

HEADER = 'minimidi/windows.hpp'
DEMO = '<a href="./demo/">Raise the echo →</a>'
CLASSES = ('Pcm', 'Track', 'Track::Transfer', 'Track::Ticket')
LESSONS = ('Setup','Mix','Advance','Borrow','Replace')
PAIRS = {'Borrow':'Track::Transfer', 'Replace':'Track::Ticket'}
EXAMPLES = {
    'Setup': 'Track slots future history prepare base',
    'Mix': 'Pcm sample add edit',
    'Advance': 'Block last_block advance current read now cell locate',
    'Borrow': 'borrow Transfer Ticket owner id data ticket busy serial begin',
    'Replace': 'receive complete receiving',
}


def lesson(row):
    name = row['name']
    if name == 'operator=':
        return 'Setup'
    if name == 'static_assert':
        return 'Setup'
    return next(k for k,v in EXAMPLES.items() if name in v.split())


def check(model):
    keys = set(model['headers'][HEADER]['declarations'])
    if len(keys) < 39:
        raise ValueError('Windows inventory shrank')
    for key in keys:
        row = model['declarations'][key]
        if row['missing']:
            raise ValueError((key,row['missing']))
        if row['kind'] != 'NAMESPACE':
            lesson(row)
    src = Path('documentation/windows.cpp')
    snippets = re.split(r'^    // (\w+)\n', src.read_text(), flags=re.M)
    blocks = dict(zip(snippets[1::2],snippets[2::2]))
    for key in keys:
        row = model['declarations'][key]
        if (row['kind'] == 'CXX_METHOD' and row['access'] == 'PUBLIC'
                and '= delete' not in row['signature']
                and not re.search(r'(?:\.|->)' + re.escape(row['name']) + r'\(', blocks[lesson(row)])):
            raise ValueError(f'Missing checked call for {key}')
    with tempfile.TemporaryDirectory() as work:
        exe = Path(work)/'lesson'
        subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-pedantic',
                        '-Iinclude',src,'-o',exe],check=True)
        subprocess.run([exe],check=True)
    demo = Path('web/demo')
    for f in ('index.html','windows.js','app.js','style.css'):
        if not (demo/f).stat().st_size:
            raise ValueError(f)
    header = Path('include',HEADER).read_bytes()
    with ZipFile(demo/'windows-demo.zip') as archive:
        if header != archive.read('include/'+HEADER) or header != (demo/'windows.hpp').read_bytes():
            raise ValueError('Stale demo header')
    print(f'{len(keys)} Windows records covered, five lesson steps passed')


def tutorial(guide, link):
    code = Path('documentation/windows.cpp').read_text()
    chunks = re.split(r'^    // (\w+)\n', code, flags=re.M)
    if chunks[1::2] != list(LESSONS):
        raise ValueError('Lesson steps changed')
    body = guide('tutorials') + '<h2>Complete program</h2><pre id="lesson">'+escape(code)+'</pre>'
    body += '<p>'+DEMO+' · '+link('cookbook','Jump to a step')+'</p>'
    for title,part in zip(chunks[1::2],chunks[2::2]):
        key = 'step-'+title
        body += f'<article id="{key}" data-title="{title}"><small>{title}</small>'+guide(key)
        body += '<pre class="excerpt">'+escape(part.removesuffix('}\n').rstrip())+'</pre>'
        body += link('lesson','Back to the complete program')
        if title in PAIRS:
            body += ' · '+link('class-'+PAIRS[title], PAIRS[title]+' guide')
        body += '</article>'
    return body


def diagrams(headers, header):
    consumers = [header(h) for h,v in headers.items() if HEADER in v['includes']]
    return f"""<h2>Where the sound lives</h2>
<figure><figcaption>Your mixer asks Track for a block. Track finds its slot in the array you own.</figcaption>
<p>Mixer → Track → one of eight slots → 32 samples</p></figure>
<h2>Which headers to include</h2>
<p>Arrows point from each consumer to what it uses.</p>
<figure><figcaption>Clang identifies the headers that include windows.hpp directly. The standard headers it uses appear on the right.</figcaption>
<p>{', '.join(consumers)} → {header(HEADER)} → <code>cstdint · cstddef · type_traits</code></p></figure>
<figure><figcaption>Block numbers from oldest to newest, before and after advancing from five to six</figcaption>
<pre>History         Current   Future
[0][1][2][3][4] → [5] → [6][7]
[1][2][3][4][5] → [6] → [7][8]</pre>
<p>Advancing once clears slot zero for block eight. A transfer holding block zero prevents this step.</p></figure>
<figure><figcaption>External access, coordinated by one owner</figcaption>
<p>Track → Transfer → external reader or writer → echoed Ticket → complete on the owning track</p>
<p>Allow time for the agent to finish and send the ticket back before the slot is needed again. Synchronize both the request and the return.
If a deadline slips, skip conflicting work until the worker stops using the slot and the owner calls complete.</p></figure>"""


def classes(page, rows, link, guide, fields):
    lookup = {r['qualified']: k for k,r in rows.items() if r['kind'] in ('CLASS_TEMPLATE','STRUCT_DECL')}
    for name in CLASSES:
        key = lookup['minimidi::'+name]
        row = rows[key]
        step = next((s for s,n in PAIRS.items() if n==name), lesson(row))
        instructions = ('<p>Save the program as <code>hit.cpp</code> beside the extracted '
                        +link('downloads','miniMIDI directory')+'. In a POSIX shell, run</p>'
                        '<pre>c++ -std=c++17 -IminiMIDI/include hit.cpp -o hit &amp;&amp; ./hit</pre>')
        if name != 'Track':
            instructions += '<p>Keep assertions enabled. A successful run finishes silently.</p>'
        body = guide('class-'+name).replace('</pre>', '</pre>'+instructions, 1)
        body += '<p>'+link('step-'+step,'Try the '+step+' step')+' · '+DEMO+'</p>'
        body += '<hr><h2>Generated C++ reference</h2>'
        body += '<p>'+link(key,'Declaration in windows.hpp')+' · '+link('annotated','Read the source')+'</p>'
        body += '<pre>#include &lt;minimidi/windows.hpp&gt;\n'+escape(row['signature'])+'</pre>'+fields(row)
        for private in (False,True):
            members = [rows[k] for k in row['members'] if (rows[k]['access']=='PRIVATE' or rows[k]['kind']=='STATIC_ASSERT') == private]
            if members:
                body += '<h2>'+('Private implementation' if private else 'Public interface')+'</h2>'
            for m in members:
                body += '<div class="member"><h3>'+link(m['id'],m['signature'])+'</h3>'+fields(m)+'</div>'
        body += '<h2>Continue exploring</h2><p>'+ ' · '.join(link('class-'+n,n) for n in CLASSES if n!=name)+'</p>'
        body += '<p>'+link('architecture','Dependencies and transfer planning')+' · '+link('ref-D01-decisions','Original design decisions')+'</p>'
        page('class-'+name,row['qualified'],body)
