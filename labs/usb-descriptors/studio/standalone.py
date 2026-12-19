"""Make the drive's Studio desk portable, including every companion link."""

import base64
import json
import re
from pathlib import Path

site = Path("build/studio")
page = (site / "START.HTM").read_text()
files = {}
for name in sorted(set(re.findall(r'href="([A-Z]+\.[A-Z]+)"', page))):
    path = site / name
    kind = {".HTM": "text/html", ".PDF": "application/pdf"}.get(path.suffix, "text/plain")
    files[name] = [kind, base64.b64encode(path.read_bytes()).decode()]

# Use blob URLs so the PDF, text files and APC app can open in new tabs.
links = """
<script>
(() => {
  const files = FILES;
  for (const link of document.querySelectorAll("a[href]")) {
    const name = link.getAttribute("href");
    if (!files[name]) continue;
    const [type, encoded] = files[name];
    const bytes = Uint8Array.from(atob(encoded), c => c.charCodeAt(0));
    link.href = URL.createObjectURL(new Blob([bytes], {type: type + ";charset=utf-8"}));
    if (link.hasAttribute("download")) link.download = name;
  }
})();
</script>
"""
portable = page.replace("  </body>", links.replace("FILES", json.dumps(files)) + "  </body>")
Path("artifacts/miniMIDI-Studio.html").write_text(portable)
