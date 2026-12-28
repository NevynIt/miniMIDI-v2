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
    'Track': 'Keep past and future audio in one array',
    'Track::Ticket': 'Identify the active transfer',
    'Track::Transfer': 'Share a slot temporarily',
}
LESSONS = {
    'Setup': 'Reserve eight slots for five past blocks, the current block and two future blocks. Each slot holds 64 bytes of audio, so the array uses 512 bytes in addition to the track object. Keep the array alive and reserved for the track through the last callback. The first call to prepare clears all eight slots. The second fails without changing them.',
    'Mix': 'Add 24000 and 12000 at frame zero. The mixer limits the sum to 32767. Write 8000 one block ahead. Finish using both pointers before advancing.',
    'Advance': 'Advance to block one. Offset −1 now gives you 32767 and offset zero gives you 8000. The track selects a slot using the low bits of the block number. Both samples stay in their original slots.',
    'Borrow': 'Lend block zero to a simulated reader. Advancing to block six would reuse its slot, so the track stays at block one. After the reader stops, complete the transfer with its original ticket. The last assertion deliberately repeats the call to check that the track rejects a duplicate.',
    'Replace': 'Replace the block one step ahead with silence and add 4000 at frame zero. Then simulate a second write that fails. Once the writer stops, pass false to complete. The call returns true because the ticket matches. The failed receive clears the block, so the next read gives you zero.',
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
    body = f"""<h2>Follow a sample through eight slots</h2>
<p>{DEMO} In the silent block inspector, advance three times. Compare the current
{term('audio-block')} with the previous one. At offset −1, write −6000 and read the sample again.
The new value replaces 12000 for subsequent reads. Restart the track to repeat the experiment.</p>
<p>Use C++17 with the downloaded headers. Save the complete program as
windows.cpp and run <code>c++ -std=c++17 -Iinclude windows.cpp -o lesson &amp;&amp; ./lesson</code>.
Keep assertions enabled. The program exits without printing anything when all checks pass. The five steps below run in order inside main.</p>
<details><summary>Complete checked program</summary><pre>{escape(code)}</pre></details>"""
    for title,part in zip(chunks[1::2],chunks[2::2]):
        body += f'<article id="step-{title}" data-title="{title}"><h2>{title}</h2><p>{LESSONS[title]}</p>'
        body += '<pre>'+escape(part.removesuffix('}\n').rstrip())+'</pre></article>'
    return body


def diagrams(headers, header):
    consumers = [header(h) for h,v in headers.items() if HEADER in v['includes']]
    return f"""<h2>Windows dependencies</h2>
<p>Arrows point from each consumer to what it uses.</p>
<figure><figcaption>Clang identifies the headers that include windows.hpp directly. The standard headers it uses appear on the right.</figcaption>
<p>{', '.join(consumers)} → {header(HEADER)} → <code>cstdint · cstddef · type_traits</code></p></figure>
<figure><figcaption>Block numbers from oldest to newest, before and after advancing from five to six</figcaption>
<pre>History         Current   Future
[0][1][2][3][4] → [5] → [6][7]
[1][2][3][4][5] → [6] → [7][8]</pre>
<p>Advancing once clears slot zero for block eight. A transfer holding block zero prevents this step.</p></figure>
<figure><figcaption>External access, coordinated by one owner</figcaption>
<p>Track → Transfer → external reader or writer → echoed Ticket → Track.complete</p>
<p>Allow time for the agent to finish and send the ticket back before the slot is needed again. Synchronize both the request and the return.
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
bytes plus the track. A new track has no storage. Call prepare once before playback.
Lookup takes constant time. An advance clears one slot per elapsed block, up to the total number of slots.</p>"""
        if name.startswith('Track::'):
            body += '<p>Use the value returned by borrow or receive. A transfer holds one pointer and a ticket. The ticket holds a track pointer and a 64-bit sequence number. Padding depends on the target. Neither value owns the storage.</p>'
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
