"""Generate offline component and net indexes from the repository's KiCad 10 boards."""
import csv
import json
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
HARDWARE = HERE.parents[2] / 'hardware'
BOARDS = {
    'base': ('base', 'Four-slot Base'),
    'baseTwo': ('base-two-slot', 'Two-slot Base'),
    'compact': ('base-dual-face', 'Compact Base'),
    'codec': ('audio', 'Audio'),
    'ui': ('ui', 'UI'),
    'compute': ('compute', 'Compute'),
    'cv': ('eurorack-cv', 'Eurorack CV'),
    'led': ('led', 'LED'),
    'processing': ('processing', 'Processing'),
    'wireless': ('processing-esp32', 'Wireless Processing'),
    'trs': ('trs-midi', 'TRS MIDI'),
    'spacer': ('spacer', 'Spacer'),
}


def records(file, keyword):
    """Read only top-level KiCad records, retaining nested pad and property fields."""
    pattern = re.compile(r'"(?:[^"\\]|\\.)*"|[()]|[^\s()"]+')
    stack = []
    for token in pattern.findall(file.read_text()):
        if token == '(':
            stack.append([])
        elif token == ')':
            record = stack.pop()
            if len(stack) == 1 and record and record[0] == keyword:
                yield record
            elif len(stack) > 1:
                stack[-1].append(record)
        else:
            stack[-1].append(token[1:-1] if token.startswith('"') else token)
    assert not stack, file


def children(record, tag):
    return (v for v in record if isinstance(v, list) and v and v[0] == tag)


def properties(record):
    return {entry[1]: entry[2] for entry in children(record, 'property')}


def rows(file):
    with file.open(encoding='utf-8-sig', newline='') as stream:
        return list(csv.DictReader(stream))


def catalogue(board):
    folder, name = BOARDS[board]
    root = HARDWARE / folder
    pcb, = root.glob('*.kicad_pcb')
    sources = [pcb.name]
    parts = {}
    for fp in records(pcb, 'footprint'):
        info = properties(fp)
        ref = info['Reference']
        assert ref not in parts, (pcb, ref)
        pins = []
        for pad in children(fp, 'pad'):
            net = next(children(pad, 'net'), None)
            pins.append([pad[1], net[-1] if net else ''])
        parts[ref] = dict(ref=ref, value=info.get('Value', ''), footprint=fp[1], pins=pins)
    for sheet in sorted(root.glob('*.kicad_sch')):
        sources.append(sheet.name)
        for symbol in records(sheet, 'symbol'):
            info = properties(symbol)
            ref = info['Reference']
            if ref.startswith('#'):
                continue
            part = parts.setdefault(ref, dict(ref=ref, value=info.get('Value', ''),
                                              footprint='', pins=[]))
            part['sheet'] = sheet.name
            if next(children(symbol, 'dnp'), ['', 'no'])[1] == 'yes':
                part['dnp'] = True
    tables = {}
    for file in sorted(root.rglob('*.csv')):
        label = str(file.relative_to(root))
        lower = file.name.lower()
        if 'bom' in lower or board == 'compute' and lower == 'placement.csv':
            sources.append(label)
            if lower == 'bom_candidates.csv':
                tables[label] = rows(file)
                continue
            for row in rows(file):
                refs = next(row[k] for k in ('Reference','Designator','Designators','Ref') if k in row)
                for ref in re.split(r'[,; ]+', refs.strip()):
                    if not ref:
                        continue
                    part = parts.setdefault(ref, dict(ref=ref, value='', footprint='', pins=[]))
                    if not part['value']:
                        part['value'] = row.get('Value') or row.get('Comment', '')
                    part['bom'] = {k:v for k,v in row.items() if v and k not in
                                   ('Reference','Designator','Designators','Ref','Footprint')}
        elif 'pinout' in lower or 'gpio_map' in lower or lower in ('button_map.csv','pixel_map.csv','discovery_addresses.csv'):
            tables[label] = rows(file)
            sources.append(label)
    return dict(id=board, name=name, folder=folder, sources=sources,
                parts=list(parts.values()), tables=tables)


def save(target, text, check):
    if check:
        assert text == target.read_text(), target
    else:
        target.write_text(text)


def package_pins():
    """Only number exposed GPIOs. The module symbol shares its library with other parts."""
    rp = next(row for row in (HARDWARE / 'processing/miniMIDI_Processing_A3.kicad_sch').read_text().splitlines()
              if row.startswith('(symbol "Universal:P_U1"'))
    esp = (HARDWARE / 'processing-esp32/Wireless.kicad_sym').read_text()
    pins = {}
    for family, source, count in [('RP2350A', rp, 30), ('ESP32-S3', esp, 36)]:
        mapping = {}
        for gpio, pad in re.findall(r'\(name "GPIO(\d+)[^"]*"[^\n]*?\(number "(\d+)"', source):
            mapping.setdefault('GP' + gpio, pad)
        assert len(mapping) == len(set(mapping.values())) == count, family
        pins[family] = dict(sorted(mapping.items(), key=lambda row: int(row[0][2:])))
    with (HARDWARE / 'compute/gpio_map.csv').open() as stream:
        for record in csv.DictReader(stream):
            assert record['QFN60_pad'] == pins['RP2350A']['GP' + record['GPIO']]
    return pins


def compute_wiring(parts):
    """Keep A0 netlist-only parts distinct from the placed KiCad footprints."""
    source = HARDWARE / 'compute/candidate_pin_connections.csv'
    placed = {p['ref']: dict(p['pins']) for p in parts}
    extra = {}
    seen = set()
    for row in rows(source):
        ref, pin, net = row['Ref'], row['Pad'], row['Net']
        assert (ref, pin) not in seen, (ref, pin)
        seen.add((ref, pin))
        if ref in placed:
            assert (placed[ref][pin] or 'NC') == net, (ref, pin, net)
        else:
            extra.setdefault(ref, {})[pin] = net
    return dict(folder='compute', sources=[source.name], parts=[
        dict(ref=ref, value='', footprint='', pins=list(pins.items()))
        for ref, pins in extra.items()
    ])


def main():
    check = '--check' in sys.argv
    boards = {key: title for key, (_, title) in BOARDS.items()}
    save(HERE / 'boards.mjs', '// Generated by build.py\nexport const boards = ' +
         json.dumps(boards, ensure_ascii=False, indent=2) + '\n', check)
    save(HERE / 'pads.mjs', '// Generated by build.py from the package symbols.\nexport const pads = ' +
         json.dumps(package_pins(), indent=2) + '\n', check)
    for board in BOARDS:
        data = catalogue(board)
        target = HERE / (board + '.json')
        text = json.dumps(data, ensure_ascii=False, separators=(',', ':')) + '\n'
        save(target, text, check)
        parts = data['parts']
        if board == 'compute':
            save(HERE / 'compute-links.mjs',
                 '// Generated by build.py. Compute interconnects from the pin table.\n'
                 'export const computeWiring = ' +
                 json.dumps(compute_wiring(parts), separators=(',', ':')) + '\n', check)
        print(board, len(parts), sum(len(p['pins']) for p in parts), [p['ref'] for p in parts if not p['footprint']][:10])


if __name__ == '__main__':
    main()
