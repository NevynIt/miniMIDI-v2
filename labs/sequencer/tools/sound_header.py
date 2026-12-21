"""Give each standalone page the same offline, opt-in monitor."""
from pathlib import Path


def with_sound(html, *, preview=None):
    assert html.count('<!-- SOUND -->') == 1
    button = ('<button type="button" id="sound" aria-pressed="false">Enable sound</button>'
              '<span id="sound-error" role="status" hidden></span>')
    css = Path('web/sound.css').read_text()
    script = Path('web/sound.js').read_text()
    if preview:
        script += Path('web/preview.js').read_text()
        if preview == 'night':
            samples = Path('build/r47/preview.json').read_text()
            script += Path('web/night-samples.js').read_text().replace('/*SAMPLES*/{}', samples)
        elif preview == 'score':
            script += Path('web/audio.js').read_text() + Path('web/score-monitor.js').read_text()
        else:
            raise ValueError(preview)
    return (html.replace('<!-- SOUND -->', button)
            .replace('<header>', f'<style>{css}</style>\n<header>', 1)
            .replace('</header>', '</header>\n<script>' + script + '</script>', 1))
