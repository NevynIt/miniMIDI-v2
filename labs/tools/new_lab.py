#!/usr/bin/env python3
"""Preview or copy the starter into one lab; never overwrite existing work."""
import argparse
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('name', help='lowercase-hyphenated lab name')
    parser.add_argument('--apply', action='store_true', help='copy after a complete preflight')
    args = parser.parse_args()
    if not re.fullmatch(r'[a-z][a-z0-9]*(?:-[a-z0-9]+)*', args.name):
        raise ValueError('Use a lowercase-hyphenated name; paths are not accepted')
    source = ROOT / '_template'
    destination = ROOT / args.name
    if destination.is_symlink() or destination.resolve().parent != ROOT:
        raise ValueError('Destination must be a real direct child of labs')
    if not (source / 'CMakeLists.txt').is_file():
        raise ValueError('Starter template not found')
    plan = []
    for path in sorted(source.rglob('*')):
        relative = path.relative_to(source)
        if any(part in ('build', '__pycache__', '.git') for part in relative.parts):
            continue
        if path.name == 'CMakeUserPresets.json' or path.suffix == '.pyc':
            continue
        if path.is_symlink():
            raise ValueError(f'Source symlink not supported: {relative}')
        if not path.is_file():
            continue
        target = destination / relative
        if target.is_symlink() or not target.resolve().is_relative_to(destination.resolve()):
            raise ValueError(f'Unsafe destination path: {relative}')
        if relative.as_posix() == 'BRIEF.md' and target.is_file():
            print('KEEP existing BRIEF.md')
            continue
        if target.exists():
            raise ValueError(f'Refusing collision: {target}; nothing has been copied')
        # Detect parent-file collisions before writing anything.
        for parent in target.parents:
            if parent == ROOT:
                break
            if parent.exists() and not parent.is_dir():
                raise ValueError(f'Parent is not a directory: {parent}')
        text = path.read_text(encoding='utf-8')
        if relative.as_posix() == 'docs/verification.md':
            text = (f'# Verification: {args.name}\n\nStatus: **not run** for this lab.\n\n'
                    'Copied from starter 0.1.0; template results are not experiment evidence. '
                    'Record native, WASM parity, real-browser, Pico cross-build and hardware '
                    'checks separately, with commit, versions, commands, results and artifacts.\n')
        plan.append((target, text))
    for target, _ in plan:
        print(('CREATE ' if args.apply else 'WOULD CREATE ') + str(target.relative_to(ROOT)))
    if args.apply:
        for target, text in plan:
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open('x', encoding='utf-8') as stream:
                stream.write(text)
        print(f'Created {len(plan)} files. No tests have been run in the destination.')
    else:
        print('Preview only. Add --apply to copy; existing briefs are preserved.')

if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError) as error:
        print(f'ERROR: {error}', file=sys.stderr)
        sys.exit(1)
