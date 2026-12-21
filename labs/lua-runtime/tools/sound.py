"""Inline the same opt-in control even in downloadable, single-file pages."""

from pathlib import Path

web = Path(__file__).resolve().parents[1] / "web"


def with_sound(page):
    assert page.count("<!--sound-->") == 1
    button = (
        '<button type="button" id="listen" aria-pressed="false">Enable sound</button>'
    )
    style = (web / "sound.css").read_text()
    script = (web / "sound.js").read_text()
    return (
        page.replace("<!--sound-->", button)
        .replace("</head>", f"<style>{style}</style></head>", 1)
        .replace(
            "</header>",
            f'</header><div id="soundError" role="status"></div><script>{script}</script>',
            1,
        )
    )
