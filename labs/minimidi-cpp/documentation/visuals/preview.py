"""Build the real site in a temporary directory, including its local demo."""
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
from unittest.mock import patch

root = Path.cwd()
sys.path.insert(0, str(root / 'documentation'))
with tempfile.TemporaryDirectory(dir=root) as temp:
    site = Path(temp) / 'web'
    shutil.copytree('web', site)
    published = (root / 'web/index.html').read_bytes()
    write = Path.write_text

    def redirect(path, *args, **kwargs):
        if path.resolve() == root / 'web/index.html':
            path = site / 'index.html'
        return write(path, *args, **kwargs)

    (site / 'index.html').unlink()
    with patch.object(Path, 'write_text', redirect):
        runpy.run_path('documentation/build_site.py', run_name='__main__')
    assert (root / 'web/index.html').read_bytes() == published
    for name in ('documentation', 'include'):
        (Path(temp) / name).symlink_to(root / name, target_is_directory=True)
    scripts = sys.argv[1:] or ['documentation/visuals/check.cjs', 'tests/site.cjs']
    for script in scripts:
        subprocess.run(['node', root / script, site], cwd=temp, check=True)
