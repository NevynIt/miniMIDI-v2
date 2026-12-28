"""Checked lesson and class pages for the first header."""
from html import escape
from pathlib import Path
import re
import subprocess
import tempfile
from zipfile import ZipFile

HEADER = 'minimidi/windows.hpp'
DEMO = '<a href="./demo/">Shape an echo →</a>'
CLASSES = {
    'Pcm': 'Mix one channel',
    'Track': 'Schedule audio in a ring',
    'Track::Ticket': 'Identify the active transfer',
    'Track::Transfer': 'Share a slot temporarily',
}
LESSONS = {
    'Setup': 'Use eight slots for five past blocks, the present and two future blocks. Each slot holds 64 bytes, so reserve 512 bytes plus the track object. Preparation clears all eight. The array must outlive the track and every callback.',
    'Mix': 'Mix two signals into frame zero. The sum clips to 32767. Put a quieter note one block ahead. Finish using both pointers before moving the clock.',
    'Advance': 'Step to block one. The clipped note moves to offset −1 and the quieter note becomes current. The mask maps absolute block numbers to slots without copying retained audio.',
    'Borrow': 'Simulate an external reader of block zero. Moving to block six would recycle its slot, so the clock stays at one. Once the reader stops, return its ticket exactly once.',
    'Replace': 'Simulate a writer one block ahead. Supply a whole quiet block before adding a sample. A second transfer illustrates cancellation after the writer stops. Acceptance of that ticket clears the failed input, so it reads as silence.',
}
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


def tutorial(term):
    code = Path('documentation/windows.cpp').read_text()
    chunks = re.split(r'^    // (\w+)\n', code, flags=re.M)
    if chunks[1::2] != list(LESSONS):
        raise ValueError('Lesson steps changed')
    body = f"""<h2>Follow a note through eight slots</h2>
<p>{DEMO} In the inspector, step forward and compare the current
{term('audio-block')} with the previous one. Try editing history.
Earlier readers heard the original. Later readers can hear your change.</p>
<p>Use C++17 with the downloaded headers. Save the complete program as
windows.cpp and run <code>c++ -std=c++17 -Iinclude windows.cpp -o lesson &amp;&amp; ./lesson</code>.
Keep assertions enabled. Success is silent. The five fragments run in order inside main.</p>
<details><summary>Complete checked program</summary><pre>{escape(code)}</pre></details>"""
    for title,part in zip(chunks[1::2],chunks[2::2]):
        body += f'<article id="step-{title}" data-title="{title}"><h2>{title}</h2><p>{LESSONS[title]}</p>'
        body += '<pre>'+escape(part.removesuffix('}\n').rstrip())+'</pre></article>'
    return body


def diagrams(headers, header):
    consumers = [header(h) for h,v in headers.items() if HEADER in v['includes']]
    return f"""<h2>Windows dependencies</h2>
<p>Arrows point from each consumer to what it uses.</p>
<figure><figcaption>Direct imports from Clang and the standard includes in the header</figcaption>
<p>{', '.join(consumers)} → {header(HEADER)} → <code>cstdint · cstddef · type_traits</code></p></figure>
<figure><figcaption>Eight-slot example at block five, from oldest to newest</figcaption>
<pre>History         Current   Future
[0][1][2][3][4] → [5] → [6][7]
[1][2][3][4][5] → [6] → [7][8]</pre>
<p>Advancing once clears slot zero for block eight. A transfer holding block zero prevents this step.</p></figure>
<figure><figcaption>External access, coordinated by one owner</figcaption>
<p>Track → Transfer → external reader or writer → echoed Ticket → Track.complete</p>
<p>Budget service and return publication before reuse. Synchronize both directions.
If a deadline slips, skip conflicting work until the agent stops and the owner retires the ticket.</p></figure>"""


def classes(page, rows, link, declaration, term):
    lookup = {r['qualified']: k for k,r in rows.items() if r['kind'] in ('CLASS_TEMPLATE','STRUCT_DECL')}
    for name,title in CLASSES.items():
        key = lookup['minimidi::'+name]
        row = rows[key]
        body = f'<h2>{title}</h2><pre>#include &lt;minimidi/windows.hpp&gt;\n{escape(row["signature"])}</pre>'
        for doc in row['documentation']:
            body += '<p>'+escape(doc['brief']+' '+doc['detail'])+'</p>'
            for param,text in doc['templates'].items():
                body += f'<p><code>{escape(param)}</code> — {escape(text)}</p>'
        body += f'<p>{DEMO} · {link("step-"+lesson(row),"Checked example")} · {declaration(key)}</p>'
        if name == 'Track':
            body += f"""<p>For a delayed note, choose enough {term('memory-history')} for the delay and
reserve {term('scheduling-lookahead')} for early writes. Allocate Slots × sizeof(Window)
bytes plus the track. Construction binds nothing. Prepare once before playback.
Lookup takes constant time. Advancing clears at most the smaller of elapsed blocks and Slots.</p>"""
        if name.startswith('Track::'):
            body += '<p>Use the value returned by borrow or receive. A transfer holds one pointer and a ticket. The ticket holds a track pointer and a block-sized serial. Padding depends on the target. Neither value owns the storage.</p>'
        for private in (False,True):
            members = [rows[k] for k in row['members'] if (rows[k]['access']=='PRIVATE' or rows[k]['kind']=='STATIC_ASSERT') == private]
            if members:
                body += '<h2>'+('Private implementation' if private else 'Public interface')+'</h2>'
            for m in members:
                doc = m['documentation'][0]
                body += '<p>'+link(m['id'],m['signature'])+' · '+escape(doc['brief']+doc['detail'])+'</p>'
        body += '<p>'+ ' · '.join(link('class-'+n,n) for n in CLASSES if n!=name)+'</p>'
        body += '<p>'+link('architecture','Dependencies and transfer planning')+' · '+link('annotated','Annotated source')+' · '+link('ref-D01-decisions','Original design decisions')+'</p>'
        page('class-'+name,row['qualified'],body)
