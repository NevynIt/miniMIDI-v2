"""Checked lesson and class pages for the first header."""
from html import escape
from pathlib import Path
import re
import subprocess
import tempfile
from zipfile import ZipFile

from visuals.slots import comparison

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
        body += '<p>Excerpt only. '+link('tutorials','Build the complete program')+' without <code>-DNDEBUG</code> so the setup calls inside assertions run.</p>'
        body += '<pre class="excerpt">'+escape(part.removesuffix('}\n').rstrip())+'</pre>'
        if title == 'Borrow':
            body += '<p>'+link('history','See why block 8 needs slot 0')+'. The diagram isolates the last step, from block 5 to 6. The program tries the whole jump from block 1.</p>'
        body += link('lesson','Back to the complete program')
        if title == 'Mix':
            body += ' · '+link('class-Track','See how to branch on a null pointer')
        if title in PAIRS:
            body += ' · '+link('class-'+PAIRS[title], PAIRS[title]+' guide')
        body += '</article>'
    return body


def diagrams(headers, header):
    consumers = [header(h) for h,v in headers.items() if HEADER in v['includes']]
    return f"""<div id="history"><h2>When can slot 0 hold block 8?</h2>
<p>This track has eight slots. Each holds 32 samples for one channel.
Five blocks lie behind the current block and two lie ahead. Compare the same slots before
and after moving forward from block 5 to block 6.</p>
{comparison()}</div>
<h2>When can the mixer reuse a slot?</h2>
<p>The owner calls <code>borrow</code>. If the data pointer is null, send nothing. Otherwise the owner sends the recorder the read-only pointer and ticket. After its last read, the recorder returns the original ticket and the outcome. The application must make the data visible before the recorder reads it and the report visible before the owner calls <code>complete</code>.</p>
<p>If the recorder is late, skip work that would conflict with it. Wait until
the recorder confirms it has finished using the slot. Check that the owner’s call to complete succeeds, then check
the clock again before retrying. <a href="#step-Borrow">Follow the recorder example</a>.</p>
<p><a href="./demo/#history">Try the silent inspector</a> to follow one click
from +2 to now. Press Restart track first. Press Advance one block twice. Restart track puts the click
back at +2. The boxes show time relative to now. The table above keeps each storage position in one row. The inspector runs without a recorder.</p>
<h2>Which headers to include</h2>
<p>To use the audio types, include <code>&lt;minimidi/windows.hpp&gt;</code>. Each arrow points from a file to the headers it includes.</p>
<p>{', '.join(consumers)} → {header(HEADER)}</p>
<p>{header(HEADER)} → <code>cstdint</code>, <code>cstddef</code>, <code>type_traits</code></p>"""


# Clang gives each constant its own identity but overlapping source ranges.
TRACK_CONSTANTS = {
    'minimidi::Track::slots': ('total capacity', 'One declaration defines two constants. '
                              'This entry covers slots, the first name before the comma.'),
    'minimidi::Track::future': ('blocks reserved ahead', 'This entry covers future, the name after the comma. '
                               'The signature starts with slots because both constants share one declaration. '
                               'The track defines slots only once.'),
}


def classes(page, rows, link, guide, fields):
    lookup = {r['qualified']: k for k,r in rows.items() if r['kind'] in ('CLASS_TEMPLATE','STRUCT_DECL')}
    for name in CLASSES:
        key = lookup['minimidi::'+name]
        row = rows[key]
        step = next((s for s,n in PAIRS.items() if n==name), lesson(row))
        checks = '' if name == 'Track' else (
            ' Omit <code>-DNDEBUG</code> so assertions run. A failed assertion stops at the reported check.')
        result = ('The program itself prints <code>8000</code>.' if name == 'Track' else 'A successful run prints nothing.')
        if name != 'Pcm':
            result += ' If the build succeeded but the program returned 1 without printing anything, check which <code>return 1</code> branch ran.'
        instructions = ('<p>Get miniMIDI.tar.gz from '+link('downloads','Downloads')+
                        '. Put the archive in an empty folder and run <code>tar xzf miniMIDI.tar.gz</code> there. '
                        'Or reuse an existing extraction. Rename any earlier hit.cpp before saving this program as '
                        '<code>hit.cpp</code> beside the miniMIDI directory.</p>'
                        '<p>Open a POSIX shell in the folder containing both <code>hit.cpp</code> and <code>miniMIDI/</code>. Use a C++17 compiler.'+checks+'</p>'
                        '<pre>c++ -std=c++17 -IminiMIDI/include hit.cpp -o hit &amp;&amp; ./hit</pre>'
                        '<p>Immediately run <code>echo $?</code>. The shell prints <code>0</code> if both the build and the run succeeded. '
                        'If compilation failed, fix the first diagnostic and retry. '+result+'</p>')
        body = guide('class-'+name).replace('</pre>', '</pre>'+instructions, 1)
        if name == 'Track':
            body += '<p>'+link('history','Compare all eight slots before and after one advance')+'</p>'
        body += '<p>'+link('step-'+step,'Try the '+step+' step')+' · '+DEMO+'</p>'
        body += '<hr><h2>Generated C++ reference</h2>'
        body += '<p>'+link(key,'Declaration in windows.hpp')+' · '+link('annotated','Read the source')+'</p>'
        body += '<pre>#include &lt;minimidi/windows.hpp&gt;\n'+escape(row['signature'])+'</pre>'+fields(row)
        for private in (False,True):
            members = [rows[k] for k in row['members'] if (rows[k]['access']=='PRIVATE' or rows[k]['kind']=='STATIC_ASSERT') == private]
            if members:
                body += '<h2>'+('Private implementation' if private else 'Public interface')+'</h2>'
            for m in members:
                constant = TRACK_CONSTANTS.get(m['qualified'])
                heading = m['name']+' · '+constant[0] if constant else m['signature']
                body += '<div class="member"><h3>'+link(m['id'],heading)+'</h3>'
                if constant:
                    body += '<pre>'+escape(m['signature'])+'</pre>'
                body += fields(m)+'</div>'
        body += '<h2>Continue exploring</h2><p>'+ ' · '.join(link('class-'+n,n) for n in CLASSES if n!=name)+'</p>'
        body += '<p>'+link('architecture','Dependencies and transfer planning')+' · '+link('ref-D01-decisions','Original design decisions')+'</p>'
        page('class-'+name,row['qualified'],body)
