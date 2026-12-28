"""Replay the accepted validation recipes in private directories."""
from functools import partial
import hashlib
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import shutil
from threading import Thread
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PRIMARY = Path('/workspace/miniMIDI-v2/labs')
ROUNDS = PRIMARY / 'orchestration/rounds'
PINS = json.loads((ROOT / 'provenance.json').read_text())
RECIPES = {
    'V01': (461, 'check.sh', 'python3 prepare.py', 'build'),
    'V02': (462, 'run.sh', 'python3 inputs.py', 'out'),
    'V03': (463, 'run.sh', 'python3 inputs.py', 'out'),
    'V04': (464, 'check.sh', 'python3 pins.py "$w" >"$w/meta"', '"$w/contracts"'),
    'V08': (468, 'check.sh', 'python3 pins.py|cmp - handoff.json', 'build/labs/contract-design/contracts'),
}


def guard():
    if (ROUNDS / 'CPP-STOP').exists():
        raise SystemExit('CPP-STOP')


def redirect(folder):
    # Keep diagnostic D03 and D04 intact for V02's historical control.
    guard()
    if not folder.resolve().is_relative_to(Path.cwd()) or Path.cwd().name not in RECIPES:
        raise ValueError('Expected a scratch experiment')
    count = 0
    for header in sorted(folder.glob('*/final/contract.hpp')):
        key = header.parents[1].name
        if key in ('D03', 'D04') and Path.cwd().name == 'V02':
            continue
        pin = PINS[key]
        source = PRIMARY / 'contract-design/web' / key / 'contract.hpp'
        if (header.read_bytes() != source.read_bytes() or
                hashlib.sha256(source.read_bytes()).hexdigest() != pin['sha256']):
            raise ValueError(f'Unexpected input {key}')
        header.write_text(f'#include <minimidi/{pin["header"]}>\n')
        count += 1
    if not count:
        raise ValueError('No headers redirected')


def replay(stage, scratch):
    guard()
    number, script, prepare, folder = RECIPES[stage]
    record = json.loads((ROUNDS / f'.contract-design-reviews/R{number}.json').read_text())
    if record['stage'] != stage or record['outcome'] != 'pass':
        raise ValueError(stage)
    rev = record['commit']
    print(stage, rev, flush=True)
    (scratch / 'web' / stage / 'index.html').unlink()
    work = scratch / "experiments" / stage
    work.mkdir(parents=True)
    tree = f'{rev}:labs/contract-design/experiments/{stage}'
    archive = subprocess.check_output(['git', 'archive', tree], cwd=ROOT.parents[1])
    subprocess.run(['tar', '-x'], input=archive, cwd=work, check=True)
    recipe = (work / script).read_text()
    if recipe.count(prepare) != 1:
        raise ValueError(prepare)
    hook = prepare + f'\npython3 "$REPLAY" {folder}'
    recipe = recipe.replace(prepare, hook)
    recipe = recipe.replace('CONTRACT-DESIGN-STOP', 'CPP-STOP')
    (work / 'replay.sh').write_text(recipe)
    env = dict(os.environ, REPLAY=str(Path(__file__).resolve()), TMPDIR=str(work),
               CPLUS_INCLUDE_PATH=str(ROOT / 'include'), PYTHONDONTWRITEBYTECODE='1')
    env.setdefault('PYTHONPATH', '')
    env['PYTHONPATH'] += ':/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools'
    env.setdefault('ATOMIC_OBJECT', '/workspace/labs/audio-buffers/labs/audio-buffers/build/r67/'
                   'pico/CMakeFiles/release.dir/opt/pico-sdk/src/rp2_common/pico_atomic/atomic.c.o')
    log = subprocess.check_output(['bash', 'replay.sh'], cwd=work, env=env,
                                  stderr=subprocess.STDOUT if stage == 'V03' else None)
    guard()
    if stage == 'V02':
        subprocess.run(['cmp', 'coverage.csv', '-'], cwd=work, check=True,
                       input=subprocess.check_output(['git', 'show', tree + '/coverage.csv'], cwd=ROOT))
    else:
        expected = (work / 'evidence.txt').read_bytes()
        if stage == 'V03':
            expected = b''.join(expected.splitlines(True)[:3])
        if log != expected:
            sys.stdout.buffer.write(log)
            raise ValueError(f'{stage} evidence differs')
    if stage == 'V01':
        subprocess.run(['python3', 'page.py'], cwd=work, env=env, check=True)
    site = scratch / 'web'
    if stage == 'V04':
        subprocess.run(['python3', 'publish.py'], cwd=work, env=env, check=True)
    else:
        (site / stage).mkdir(exist_ok=True)
        shutil.copyfile(work / 'index.html', site / stage / 'index.html')
    snapshot = PRIMARY / 'contract-design/web' / stage / 'index.html'
    if (site / stage / 'index.html').read_bytes() != snapshot.read_bytes():
        raise ValueError(f'{stage} snapshot differs')
    guard()
    env['PLAYWRIGHT_BROWSERS_PATH'] = '/opt/playwright'
    if stage == 'V03':
        for name in ('golden.csv', 'adapters.hpp'):
            shutil.copyfile(work / name, site / stage / name)
    if stage in ('V01', 'V03'):
        command = ['/opt/browser-venv/bin/python', 'browser.py']
    elif stage == 'V02':
        command = ['python3', 'local.py']
    else:
        command = ['node', 'browser.cjs']
    if stage == 'V04':
        handler = partial(SimpleHTTPRequestHandler, directory=str(site))
        with ThreadingHTTPServer(('127.0.0.1', 0), handler) as server:
            Thread(target=server.serve_forever, daemon=True).start()
            try:
                command.append(f'http://127.0.0.1:{server.server_port}')
                subprocess.run(command, cwd=work, env=env, check=True)
            finally:
                server.shutdown()
    else:
        subprocess.run(command, cwd=work, env=env, check=True)
    print(stage, 'PASS', flush=True)


if __name__ == '__main__':
    if len(sys.argv) == 2:
        redirect(Path(sys.argv[1]))
    else:
        with tempfile.TemporaryDirectory(dir=ROOT) as temp:
            site = Path(temp) / 'web'
            guard()
            shutil.copytree(PRIMARY / 'contract-design/web', site)
            for stage in RECIPES:
                replay(stage, Path(temp))
