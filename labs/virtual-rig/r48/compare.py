"""R48 expected digital outputs and a standard-library comparison for R63."""
import argparse
import csv
import gzip
from hashlib import sha256
import io
import json
from pathlib import Path
import struct
import subprocess
import sys
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parent
BUILD = ROOT.parent / 'build/r48'
CASES = BUILD / 'cases'
RESULTS = ROOT / 'results'
ARCHIVE = 'expectations.tar.xz'
TAPS = ('switchback', 'echo', 'afterglow', 'pcs')


def require(ok, detail):
    if not ok:
        raise ValueError(detail)


def verify():
    # The producer's verifier authenticates the measurements against the
    # retained receipts and reconstructs the projected reference independently.
    r37 = BUILD / 'r37'
    with tempfile.TemporaryDirectory(dir=BUILD) as folder:
        export = Path(folder) / 'checked'
        subprocess.run([sys.executable, '-B', r37 / 'replay.py', '--export', export], check=True)
        raw = (BUILD / 'wasm.pio').read_bytes()
        require(raw == (export / 'lane.pio').read_bytes(), 'WASM lane differs from R37')
        windows = (1399, 1400, 1610, 1620, 1632, 5554, 5555, 5777)
        witnesses = b''.join(raw[1024*k:1024*(k+1)] for k in windows) * 3
        require(witnesses == gzip.decompress((r37/'results/witness.bin.gz').read_bytes()),
                'WASM differs at a retained witness')
        with (export / 'trace.csv').open() as a, (BUILD / 'slots.csv').open() as b:
            reference, wasm = list(csv.DictReader(a)), list(csv.DictReader(b))
        require(len(reference) == len(wasm) == 7500, 'slot count')
        for k, (expected, observed) in enumerate(zip(reference, wasm)):
            for name, value in observed.items():
                for field in ([s+'_'+name for s in 'ABC'] if name in ('lane', 'audio') else [name]):
                    require(value == expected[field], f'slot {k} {field} = {value}, expected {expected[field]}')
        require(sum('-' in r['present'] for r in wasm) == 232, 'withdrawal length')
        lane = (export / 'lane.u16le').read_bytes()
        pcm = (CASES / 'reference.s16le').read_bytes()
        for f, channels in enumerate(struct.iter_unpack('<16h', lane)):
            require(struct.unpack_from('<4h', pcm, 8*f) == (channels[2], channels[3], channels[5], 0),
                    f'PCM taps at {f}')
        print('R37 match for 3,840,000 lane words, 720,000 PCM samples, 22,500 board records '
              '(flags and hashes), 24 raw witnesses, grants and Switchback keys.')


def record():
    RESULTS.mkdir(exist_ok=True)
    for name in ['events.csv', 'summary.json']:
        (RESULTS / name).write_bytes((CASES / name).read_bytes())
    # Fixed timestamps and file order. Plain tar readers can extract every
    # four-channel take and the corresponding slot intervals without this lab.
    with tarfile.open(RESULTS / ARCHIVE, 'w:xz', preset=5) as archive:
        for case in json.loads((RESULTS/'summary.json').read_text())['cases']:
            for suffix in ('.s16le', '.csv'):
                name = case['id'] + suffix
                raw = (CASES / name).read_bytes()
                info = tarfile.TarInfo(name)
                info.size = len(raw)
                archive.addfile(info, io.BytesIO(raw))


def digest(raw):
    return sha256(raw).hexdigest()


def diff_pcm(expected, observed, tap=None):
    if tap is not None:
        i = TAPS.index(tap)
        data = bytearray(len(expected)//4)
        data[0::2], data[1::2] = expected[2*i::8], expected[2*i+1::8]
        expected = data
    require(len(observed) == len(expected), f'PCM bytes {len(observed)}, expected {len(expected)}')
    if observed != expected:
        first = next(i for i, (a, b) in enumerate(zip(expected, observed)) if a != b) // 2
        f = first if tap else first // 4
        name = tap or TAPS[first % 4]
        want, got = (struct.unpack_from('<h', v, first*2)[0] for v in (expected, observed))
        raise ValueError(f'PCM frame {f}, slot {f//32}+{f%32}, {name} = {got}, expected {want}')


def rows(data):
    reader = csv.DictReader(io.StringIO(data.decode()))
    k = 0
    for row in reader:
        end = int(row['end_slot'])
        require(k == int(row['start_slot']) and k < end <= 7500, f'interval gap or overlap at slot {k}')
        for _ in range(k, end):
            yield row
        k = end
    require(k == 7500, f'missing intervals after slot {k}')


def diff_owners(expected, observed):
    left, right = list(rows(expected)), list(rows(observed))
    # A capture can split a span into smaller runs, but cannot omit a field.
    for k, (want, got) in enumerate(zip(left, right)):
        for name, value in want.items():
            if name not in ('start_slot', 'end_slot') and got.get(name) != value:
                raise ValueError(f"slot {k}, {name} = {got.get(name)}, expected {value}")


def check():
    for name in ['events.csv', 'summary.json']:
        require((CASES/name).read_bytes() == (RESULTS/name).read_bytes(), f'changed {name}')
    with tarfile.open(RESULTS / ARCHIVE) as archive:
        for case in json.loads((RESULTS/'summary.json').read_text())['cases']:
            for ext, key, compare in [('.s16le','pcm',diff_pcm), ('.csv','ownership',diff_owners)]:
                name = case['id'] + ext
                data = archive.extractfile(name).read()
                require(digest(data) == case[key], f'saved {name} mismatch')
                compare(data, (CASES/name).read_bytes())
        for test, expected, actual, part in (
            (diff_pcm, 'reference.s16le', 'frame.s16le', 'frame 70317'),
            (diff_owners, 'reference.csv', 'missing.csv', 'slot 1490'),
        ):
            try:
                test(archive.extractfile(expected).read(), archive.extractfile(actual).read())
            except ValueError as exc:
                require(part in str(exc), str(exc))
            else:
                raise ValueError(f'failed to detect {part}')
    print('All R63 captures and ownership intervals match. Deliberate mismatches detected.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', help='verify, check, record or case ID')
    parser.add_argument('--pcm', type=Path, help='four interleaved little-endian PCM16 taps at 48 kHz')
    parser.add_argument('--tap', choices=TAPS, help='use one mono PCM16 tap instead')
    parser.add_argument('--owners', type=Path, help='complete slot-interval CSV')
    args = parser.parse_args()
    if args.action in ('verify','record','check'):
        return {'verify':verify, 'record':record, 'check':check}[args.action]()
    cases = {c['id']: c for c in json.loads((RESULTS / 'summary.json').read_text())['cases']}
    if args.action not in cases or not (args.pcm or args.owners) or (args.tap and not args.pcm):
        parser.error('specify one of '+', '.join(cases)+' and --pcm and/or --owners')
    with tarfile.open(RESULTS / ARCHIVE) as archive:
        for path, ext, key in [(args.pcm,'.s16le','pcm'),(args.owners,'.csv','ownership')]:
            if path:
                expected = archive.extractfile(args.action+ext).read()
                require(digest(expected) == cases[args.action][key], 'expected data mismatch')
                if key == 'pcm':
                    diff_pcm(expected, path.read_bytes(), args.tap)
                else:
                    diff_owners(expected, path.read_bytes())
                print(args.action, args.tap if args.tap and key=='pcm' else key, 'match')


if __name__ == '__main__':
    try:
        main()
    except ValueError as e:
        sys.exit(str(e))
