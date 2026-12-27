"""Lossless desktop adapter. All addresses and indices start at zero."""
import argparse
import hashlib
import html
import json
from pathlib import Path
import struct

SIZE, BASE, STRIDE, TAIL = 169092, 740, 2600, 167140
FIELDS = dict(mask=(2, 1, 63), velocity=(3, 1, 127), flip=(5, 0, 127))


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(data):
    if type(data) is not bytes or len(data) != SIZE or data[:8] != struct.pack('<4sI', b'RUSE', SIZE):
        raise ValueError('unsupported file or size')
    return data


def pattern(data, index):
    read(data)
    if not 0 <= index < 64:
        raise ValueError('block outside 0..63')
    pos = BASE + index * STRIDE
    return data[pos:pos + STRIDE]


def encode(data):
    return read(data)[:BASE] + b''.join(pattern(data, i) for i in range(64)) + data[TAIL:]


def preview(data, field, value, block=0, step=0):
    read(data)
    if data[8:12] != bytes(4) or data[12:16] not in [struct.pack('<I', i) for i in (1, 2, 4, 12, 13)]:
        raise ValueError('unfamiliar header, replay only')
    if field in ('tempo', 'swing'):
        offset, low, high = (52, 40, 240) if field == 'tempo' else (53, 20, 80)
    else:
        p = pattern(data, block)
        if not 0 <= step < 32 or field not in FIELDS:
            raise ValueError('unknown field or step')
        row = p[step*8:step*8+8]
        if not (1 <= row[0] <= 127 and 1 <= row[1] <= 96 and 1 <= row[2] <= 63
                and 1 <= row[3] <= 127 and 1 <= row[4] <= 7
                and (row[5] < 128 or row[5] == 255) and row[6:] == bytes(2)):
            raise ValueError('no recognized active step here')
        delta, low, high = FIELDS[field]
        offset = BASE + block*STRIDE + step*8 + delta
    valid = lambda n: low <= n <= high or (field == 'flip' and n == 255)
    if not valid(value) or not valid(data[offset]) or data[offset] == value:
        raise ValueError('out of range or unchanged')
    out = data[:offset] + bytes([value]) + data[offset+1:]
    return out, dict(source=sha(data), result=sha(out), offset=offset, length=1,
                     field=field, before=data[offset], after=value)


def report(data):
    read(data)
    yield '<!doctype html><meta charset=utf-8><title>Rhythm • byte inspector</title>'
    yield '<style>body{font:16px system-ui;background:#10202a;color:#fff}summary{cursor:pointer;padding:8px}pre{color:#8aedda}</style>'
    yield '<h1>Rhythm • ' + html.escape(data[16:48].decode('ascii','replace')) + '</h1>'
    yield f'<p>{sha(data)} · timing candidates {list(data[52:55])}</p>'
    yield '<p>Raw blocks • tentative hit mask and flip. Select a row to inspect every step.</p>'
    for i in range(64):
        p = pattern(data, i)
        line = ''.join('●' if m else '·' for m in p[2:256:8])
        yield f'<details><summary>Block {i:02} <code>{line}</code> settings {p[256:260].hex()}</summary>'
        yield '<pre>offset  step   pitch gate mask vel prob flip    raw hex'
        for j in range(32):
            row = p[j*8:j*8+8]
            yield f'{BASE+i*STRIDE+j*8:6}  {j:4}   ' + ''.join(f'{v:4}' for v in row[:6]) + '   ' + row.hex()
        yield '</pre></details>'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--inspect', type=Path)
    parser.add_argument('--edit', nargs=4, metavar=('FIELD','VALUE','BLOCK','STEP'))
    parser.add_argument('--accept', help='preview result SHA256')
    parser.add_argument('--new', type=Path)
    args = parser.parse_args()
    with args.source.open('rb') as f:
        data = read(f.read(SIZE+1))
    out = encode(data)
    info = dict(source=sha(data), result=sha(out), size=len(data))
    if args.edit:
        field, *nums = args.edit
        out, info = preview(data, field, *map(int, nums))
    print(json.dumps(info))
    if args.inspect:
        with args.inspect.open('x', encoding='utf8') as f:
            print(*report(data), sep='\n', file=f)
    if args.new:
        if args.accept != info['result']:
            parser.error('review the preview and supply --accept RESULT_HASH')
        with args.new.open('xb') as f:
            f.write(out)


if __name__ == '__main__':
    main()
