"""Desktop only. Treat the archive root as the card root."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import stat
import struct
import unicodedata
import zipfile

LIMIT = 256 << 20
FMT = struct.pack('<4s4sIHHIIHH4s', b'WAVE', b'fmt ', 16, 1, 1, 48000, 96000, 2, 16, b'data')


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def validate(tree):
    seen = {}
    total = 0
    require(0 < len(tree) <= 8192, 'entry count')
    for path, data in tree.items():
        parts = path.split('/')
        require(len(parts) <= 16, 'depth')
        for i, part in enumerate(parts):
            require(part and not part.endswith((' ', '.')) and
                    not re.search(r'[\x00-\x1f<>:"\\|?*]', part) and
                    not re.fullmatch(r'(?i)(con|aux|nul|prn|com[0-9]|lpt[0-9])', part.split('.')[0]),
                    'unsafe component')
            name = '/'.join(parts[:i+1])
            key = unicodedata.normalize('NFC', name.casefold())
            identity = (name, i+1 < len(parts) or data is None)
            require(seen.setdefault(key, identity) == identity, 'path collision')
        if data is not None:
            require(type(data) is bytes, 'immutable bytes required')
            total += len(data)
            require(total <= LIMIT, 'size')
    return tree


def read(source):
    source = Path(source)
    require(not source.is_symlink(), 'linked input')
    tree = {}
    total = 0

    def add(name, size, loader):
        nonlocal total
        total += size
        require(total <= LIMIT and len(tree) < 8192, 'input budget')
        require(name not in tree, 'duplicate')
        data = loader() if loader else None
        require(size == (0 if data is None else len(data)), 'short input')
        tree[name] = data

    if source.is_dir():
        def walk(folder):
            for p in folder.iterdir():
                name = p.relative_to(source).as_posix()
                require(name.count('/') < 16 and not p.is_symlink(), 'unsafe tree')
                if p.is_dir():
                    add(name, 0, None)
                    walk(p)
                else:
                    require(p.is_file(), 'special file')
                    add(name, p.stat().st_size, p.read_bytes)
        walk(source)
    else:
        require(source.is_file() and source.stat().st_size <= LIMIT, 'archive size')
        with zipfile.ZipFile(source) as z:
            for i in z.infolist():
                folder = i.is_dir()
                require(i.orig_filename == i.filename and
                        stat.S_IFMT(i.external_attr >> 16) in (0, stat.S_IFDIR if folder else stat.S_IFREG),
                        'special entry')
                add(i.filename.removesuffix('/'), i.file_size, None if folder else lambda: z.read(i))
    validate(tree)
    for name in list(tree):
        for parent in Path(name).parents:
            if parent != Path('.'):
                tree.setdefault(parent.as_posix(), None)
    return validate(tree)


def write(tree, dest):
    """Call only after reviewing the diff. Use a private, stable local parent."""
    tree = validate(dict(tree))
    dest = Path(dest)
    dest.mkdir(mode=0o700)
    for name, data in sorted(tree.items()):
        p = dest / name
        if data is None:
            p.mkdir(parents=True, exist_ok=True)
        else:
            p.parent.mkdir(parents=True, exist_ok=True)
            with p.open('xb') as f:
                require(f.write(data) == len(data), 'short write')
    require(read(dest) == tree, 'reread mismatch')


def kind(name):
    parts = name.split('/')
    if any(p == '__MACOSX' or p == '.DS_Store' or p.startswith('._') for p in parts):
        return 'mac'
    if len(parts) == 4 and parts[0] in ('Tracks', 'Rhythm'):
        for folder, ext in [('Sessions','ncs'), ('Patches','cpb'), ('PCM','wav'),
                            ('meta','ncm'), ('GridFx','ncg')]:
            if parts[2] == folder and name.lower().endswith('.'+ext):
                return ext
    return 'unknown'


def frames(data):
    require(len(data) >= 46 and len(data) % 2 == 0 and data[:4] == b'RIFF'
            and data[8:40] == FMT and int.from_bytes(data[4:8], 'little') == len(data)-8
            and int.from_bytes(data[40:44], 'little') == len(data)-44, 'unsupported WAV')
    return (len(data)-44)//2


def inventory(tree):
    for name, data in sorted(tree.items()):
        if data is None:
            continue
        k = kind(name)
        row = dict(path=name, kind=k, size=len(data), sha256=sha(data))
        match = re.match(r'([0-9]{2,3})_', name.split('/')[-1])
        if match and k not in ('mac', 'unknown'):
            row['slot'] = int(match[1])
        if k == 'wav':
            try:
                row.update(frames=frames(data), offset=44, format='s16le mono 48000')
            except ValueError:
                row['format'] = 'unsupported'
        yield row


def patch(tree, path, expected, spans):
    """Apply sorted (offset, replacement bytes) with unchanged file length."""
    old = tree[path]
    require(kind(path) != 'mac' and sha(old) == expected, 'wrong base')
    buf = bytearray(old)
    end = 0
    for start, data in spans:
        require(end <= start and data and start+len(data) <= len(old), 'invalid span')
        end = start+len(data)
        buf[start:end] = data
    require(buf != old, 'no edit')
    return {**tree, path: bytes(buf)}


def replace(tree, path, wav):
    require(kind(path) == 'wav' and frames(tree[path]) == frames(wav), 'need same frames')
    model, pack, _, _ = path.split('/')
    require(re.fullmatch('[0-9]{2}_.+', pack), 'pack name')
    siblings = [name for name in tree if name.startswith(model+'/'+pack[:2]+'_')
                and name.count('/') == 1]
    require(siblings == [model+'/'+pack] and int(pack[:2]) < 31, 'ambiguous Pack slot')
    slots = set()
    total = 0
    for name, data in tree.items():
        if not name.startswith(f'{model}/{pack}/PCM/') or kind(name) == 'mac':
            continue
        match = re.fullmatch(r'([0-9]{2,3})_.+\.wav', name.split('/')[-1])
        require(kind(name) == 'wav' and match, 'ambiguous PCM folder')
        slot = int(match[1])
        require(match[1] == f'{slot:02}' and slot not in slots and
                slot < (64 if model == 'Tracks' else 128), 'slot collision or range')
        slots.add(slot)
        n = frames(data)
        require(n <= (4718400 if model == 'Tracks' else 1440000), 'sample length')
        total += n
    require(total <= (9436800 if model == 'Tracks' else 10944000), 'Pack duration')
    return patch(tree, path, sha(tree[path]), [(44, wav[44:])])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('source')
    parser.add_argument('--replace', nargs=2, metavar=('PATH','WAV'))
    parser.add_argument('--save')
    parser.add_argument('--browse', action='store_true')
    parser.add_argument('--approve')
    args = parser.parse_args()
    src = Path(args.source).resolve()
    tree = read(args.source)
    out = tree
    if args.replace:
        path, file = args.replace
        f = Path(file)
        require(f.is_file() and f.stat().st_size == len(tree[path]), 'replacement size')
        out = replace(tree, path, f.read_bytes())
        print(json.dumps(dict(path=path, before=sha(tree[path]), after=sha(out[path]),
                              allowed=[44,len(out[path])], frames=frames(out[path]))))
    report = json.dumps([list(inventory(out)), sorted(k for k,v in out.items() if v is None)])
    token = sha((report + json.dumps(list(inventory(tree)))).encode())
    if not args.save:
        if args.browse:
            rows = list(inventory(out))
            while True:
                try:
                    query = input('Filter paths (blank lists all, :q exits) > ')
                except EOFError:
                    break
                if query == ':q':
                    break
                for row in rows:
                    if query.casefold() in row['path'].casefold():
                        duration = f"{row['frames']/48000:7.3f}s" if 'frames' in row else ' '*8
                        print(f"{row['kind']:7} {row['size']:9} {duration} {row['sha256'][:12]}",
                              json.dumps(row['path']))
        else:
            print(report)
        print('Preview SHA256', token)
    else:
        require(args.approve == token and src not in Path(args.save).resolve().parents,
                'preview first and choose an external destination')
        write(out, args.save)
        print('Verified', token)


if __name__ == '__main__':
    main()
