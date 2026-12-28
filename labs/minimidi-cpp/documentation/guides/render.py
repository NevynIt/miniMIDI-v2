"""Small, escaped renderer for the page fragments in play.md."""
from html import escape
from pathlib import Path
import re

parts = re.split(r'^## (.+)$', Path(__file__).with_name('play.md').read_text(), flags=re.M)
sections = dict(zip(parts[1::2], parts[2::2]))
if parts[0].strip() or len(sections) != len(parts)//2:
    raise ValueError('Unexpected preamble or duplicate guide key')

# Only link explicit senses in prose. Never rewrite a program or identifier.
DESTINATIONS = {
    'Pcm': 'class-Pcm', 'Track': 'class-Track', 'Ticket': 'class-Track::Ticket',
    'Transfer': 'class-Track::Transfer', 'windows.hpp': 'minimidi/windows.hpp',
    'Playground': 'playground', 'Getting started': 'start', 'Tutorials': 'tutorials',
    'miniMIDI Contract Design': 'ref-D01',
    **{s: 'step-'+s for s in ('Setup','Mix','Advance','Borrow','Replace')},
}
SENSES = {'block':'audio-block', 'frame':'audio-frame', 'sample':'audio-sample',
          'history':'memory-history', 'slot':'memory-slot', 'offset':'scheduling-offset',
          'clipping':'audio-saturation', 'pointer':'memory-view'}
INLINE = re.compile(r'`([^`]+)`|(?<!\w)(' +
                    '|'.join(map(re.escape, [*DESTINATIONS,*SENSES])) + r')(?!\w)')


def render(key, link, term, download=''):
    seen = set()
    headings = 0

    def inline(match):
        code, word = match.groups()
        if code:
            return '<code>'+escape(code)+'</code>'
        if word in seen or DESTINATIONS.get(word) == key:
            return escape(word)
        seen.add(word)
        if word in SENSES:
            return term(SENSES[word], word)
        return link(DESTINATIONS[word], word)

    out = []
    chunks = re.split(r'^```(?:cpp|sh)\n(.*?)^```$', sections[key], flags=re.M|re.S)
    for i,chunk in enumerate(chunks):
        if i % 2:
            out.append('<pre class="program">'+escape(chunk)+'</pre>')
            continue
        if '```' in chunk:
            raise ValueError(f'Unsupported fence in {key}')
        for block in chunk.strip().split('\n\n'):
            if not block:
                continue
            if block.startswith('### '):
                headings += 1
                title = block[4:]
                anchor = key+'-'+re.sub('[^a-z0-9]+','-',title.lower()).strip('-')
                starter = key == 'start' and headings == 2
                if starter:
                    anchor = 'start-run-the-starter'
                out.append(f'<h2 id="{anchor}">'+link(anchor,title)+'</h2>')
                if starter:
                    out.append(download)
            else:
                out.append('<p>'+INLINE.sub(inline,escape(block,quote=False))+'</p>')
    return ''.join(out)
