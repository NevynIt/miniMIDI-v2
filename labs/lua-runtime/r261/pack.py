from html import escape
from pathlib import Path

license_path = Path("LICENSE") if Path("LICENSE").exists() else Path("../../../LICENSE")
page = (
    Path("page.html")
    .read_text()
    .replace(
        "LICENSE_TEXT",
        escape(license_path.read_text() + Path("LUA-LICENSE.txt").read_text()),
    )
)
engine = Path("build/console.js").read_text().replace("</script>", r"<\/script>")
Path("build/r261.html").write_text(page.replace("ENGINE_TEXT", engine))
