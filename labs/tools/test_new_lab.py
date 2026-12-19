#!/usr/bin/env python3
"""Exercise initializer in a temporary labs tree; no repository mutations."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

class InitializerTests(unittest.TestCase):
    def test_copy_and_refusal(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / 'labs'
            (root / 'tools').mkdir(parents=True)
            shutil.copy2(ROOT / 'tools/new_lab.py', root / 'tools/new_lab.py')
            shutil.copytree(ROOT / '_template', root / '_template',
                            ignore=shutil.ignore_patterns('build', '__pycache__', '*.pyc'))
            target = root / 'synth-engine'
            target.mkdir()
            (target / 'BRIEF.md').write_text('KEEP BRIEF\n')
            (target / 'START_HERE.md').write_text('KEEP HANDOFF\n')
            def run(*args):
                return subprocess.run([sys.executable, str(root / 'tools/new_lab.py'), *args],
                                      capture_output=True, text=True, timeout=30)
            result = run('synth-engine')
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertFalse((target / 'CMakeLists.txt').exists())
            result = run('synth-engine', '--apply')
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual((target / 'BRIEF.md').read_text(), 'KEEP BRIEF\n')
            self.assertEqual((target / 'START_HERE.md').read_text(), 'KEEP HANDOFF\n')
            self.assertTrue((target / 'CMakeLists.txt').is_file())
            self.assertIn('**not run**', (target / 'docs/verification.md').read_text())
            self.assertFalse((target / 'build').exists())
            result = run('synth-engine', '--apply')
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('collision', result.stderr)
            self.assertNotEqual(run('../bad', '--apply').returncode, 0)
            result = run('fresh-lab', '--apply')
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertTrue((root / 'fresh-lab/BRIEF.md').is_file())
            self.assertIn('return-to-the-labs-index', (root / 'fresh-lab/AGENTS.md').read_text())
            self.assertIn('href="/minimidi"', (root / 'fresh-lab/web/index.html').read_text())

if __name__ == '__main__':
    unittest.main()
