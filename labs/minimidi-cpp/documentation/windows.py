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
<figure><figcaption>Each slot in this example holds 32 samples for one channel. Ask Track for a block and it finds the slot in your array.</figcaption>
<p>Mixer → Track → one of eight slots → 32 samples</p></figure>
<figure><figcaption>Read each row from oldest to newest. The numbers identify blocks. The first row shows block 5 playing and the second shows block 6.</figcaption>
<pre>History         Current   Future
[0][1][2][3][4] → [5] → [6][7]
[1][2][3][4][5] → [6] → [7][8]</pre>
<p>Block 0 drops out of history. Block 8 comes into reach. Both use slot 0, so the track clears that slot for block 8. If a recorder still holds block 0, the move fails and the first row still applies.</p></figure>
<figure><figcaption>How a recorder returns a block</figcaption>
<p>Track → Transfer → recorder → original Ticket → owner calls complete</p>
<p>Allow time for the recorder to copy the data and send back the ticket before the mixer needs the slot again. Synchronize both the request and the return.
If a deadline slips, skip conflicting work until the recorder stops using the slot and the owner calls complete.</p></figure>
<h2>Which headers to include</h2>
<p>To use the audio types, include <code>&lt;minimidi/windows.hpp&gt;</code>. Each arrow points from a file to the headers it includes.</p>
<figure><figcaption>The files on the left include windows.hpp directly. On the right are the standard C++ headers that windows.hpp includes.</figcaption>
<p>{', '.join(consumers)} → {header(HEADER)} → <code>cstdint · cstddef · type_traits</code></p></figure>"""


def classes(page, rows, link, guide, fields):
    lookup = {r['qualified']: k for k,r in rows.items() if r['kind'] in ('CLASS_TEMPLATE','STRUCT_DECL')}
    for name in CLASSES:
        key = lookup['minimidi::'+name]
        row = rows[key]
        step = next((s for s,n in PAIRS.items() if n==name), lesson(row))
        instructions = ('<p>Download and extract the library from '
                        +link('downloads','Downloads')+'. Save this program as <code>hit.cpp</code> beside the extracted <code>miniMIDI</code> directory. Open a POSIX shell there and run</p>'
                        '<pre>c++ -std=c++17 -IminiMIDI/include hit.cpp -o hit &amp;&amp; ./hit</pre>')
        if name != 'Track':
            instructions += '<p>Keep assertions enabled. Success returns you to the shell without printing anything. An assertion failure stops the program at the failed check.</p>'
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
