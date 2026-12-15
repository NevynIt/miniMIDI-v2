#!/usr/bin/env python3
"""Local, dependency-free task runner. Never installs tools or changes firmware."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]

def call(args):
    print('+ ' + ' '.join(map(str, args)), flush=True)
    subprocess.run(list(map(str, args)), cwd=ROOT, check=True)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('task', choices=['doctor', 'native', 'sanitize', 'wasm', 'parity', 'serve', 'pico'])
    parser.add_argument('--port', type=int, default=8000)
    args = parser.parse_args()
    if args.task == 'doctor':
        for tool in ['cmake', 'ninja', 'c++', 'emcc', 'node', 'arm-none-eabi-g++']:
            path = shutil.which(tool)
            print(f'{tool}: {path or "NOT FOUND"}')
            if path:
                call([path, '--version'])
        print(json.dumps(json.loads((ROOT / 'toolchains.json').read_text()), indent=2))
        return
    if args.task in ('native', 'sanitize', 'wasm'):
        preset = {'native':'native', 'sanitize':'native-sanitize', 'wasm':'wasm'}[args.task]
        if preset == 'wasm':
            sdk = os.environ.get('EMSDK')
            if not sdk or not (Path(sdk) / 'upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake').is_file():
                raise RuntimeError('Activate the pinned emsdk first; EMSDK must point to its root')
            compiler = shutil.which('emcc')
            if not compiler:
                raise RuntimeError('emcc missing from PATH; source emsdk_env.sh')
            expected = json.loads((ROOT / 'toolchains.json').read_text())['emscripten']
            version = subprocess.check_output([compiler, '--version'], text=True)
            if not re.search(r'(?<![0-9.])' + re.escape(expected) + r'(?![0-9.])', version):
                raise RuntimeError(f'Expected Emscripten {expected}; explicitly update the pin and reverify to change it')
        call(['cmake', '--preset', preset])
        call(['cmake', '--build', '--preset', preset])
        if preset != 'wasm':
            call(['ctest', '--preset', preset])
    elif args.task == 'parity':
        binary = ROOT / 'build/native' / ('lab_tests.exe' if os.name == 'nt' else 'lab_tests')
        if not binary.is_file() or not (ROOT / 'build/wasm/web/lab.wasm').is_file():
            raise RuntimeError('Build native and wasm first')
        call(['node', 'tools/parity.mjs', binary, ROOT / 'tests/fixtures/gain.csv'])
    elif args.task == 'serve':
        if not (ROOT / 'build/wasm/web/lab.wasm').is_file():
            raise RuntimeError('Build wasm first')
        if not 1 <= args.port <= 65535:
            raise RuntimeError('Invalid port')
        call([sys.executable, '-m', 'http.server', str(args.port), '--bind', '127.0.0.1', '--directory', ROOT / 'build/wasm/web'])
    elif args.task == 'pico':
        if not os.environ.get('PICO_SDK_PATH'):
            raise RuntimeError('Set PICO_SDK_PATH to an installed, pinned SDK; no download is performed')
        call(['cmake', '-S', 'platform/pico', '-B', 'build/pico', '-G', 'Ninja', '-DPICO_BOARD=pico'])
        call(['cmake', '--build', 'build/pico'])

if __name__ == '__main__':
    try:
        main()
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f'ERROR: {error}', file=sys.stderr)
        sys.exit(1)
    except KeyboardInterrupt:
        sys.exit(130)
