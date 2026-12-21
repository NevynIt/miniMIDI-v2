"""One ordered list of headless USB operations and channel messages."""
import csv
from pathlib import Path

reference = Path('../build-r87/dsp-vm/r64/results')
boot, plug, pull, mute, panic, resume = range(1, 7)
a, b, x = range(3)
# Each message is logical input, status, data 1, data 2. Source bit 7 uses the expired lease.
on = [0, 0x9f, 60, 101]
off = [0, 0x8f, 60, 19]
zero = [0, 0x9f, 60, 0]
two = [1, 0x92, 60, 70]
up2 = [1, 0x92, 60, 0]
down = [0, 0xbf, 64, 127]
up = [0, 0xbf, 64, 0]


def build():
    cases = {}

    def add(name, length, ops=(), midi=(), preset=0, connected=True, lose=False):
        cases[name] = dict(frames=length, actions=[[0, boot, preset + 256*connected + 512*lose],
                                                    *ops], midi=list(midi))

    for row in csv.DictReader((reference / 'render.csv').open()):
        if row['path'] != 'shared':
            continue
        name = row['score']
        data = [[int(e['frame']), int(e['source']) - 1,
                 {'on': 144, 'off': 128, 'cc': 176}[e['event']] + int(e['channel']) - 1,
                 int(e['a']), int(e['b'])]
                for e in csv.DictReader((reference / 'events.csv').open()) if e['score'] == name]
        add('r64-' + name, int(row['frames']), midi=data)

    basic = [[128, *on], [256, *two], [384, *down], [512, *off], [768, *up2], [1024, *up]]
    for preset, name in enumerate(('fresh', 'split', 'external', 'empty', 'muted-boot', 'invalid')):
        add(name, 12288, midi=basic, preset=preset)
    for title, order in [('keys-first', [a,b,x]), ('stage-first', [x,b,a])]:
        add(title, 12288, [[64, plug, order[0]], [128, plug, order[1]], [192, plug, order[2]]],
            [[256, *on], [320, *two], [384, *off], [448, *up2]], connected=False)
    add('join-held', 12288, [[64, plug, a], [384, plug, x]],
        [[128, *on], [512, *off], [768, *two], [896, *on], [1152, *zero]], connected=False)
    add('pending-split', 12288, [[64, plug, a], [128, plug, b], [512, plug, x]],
        [[192, *on], [256, *two], [320, *off], [384, *up2], [768, *on], [896, *zero]],
        preset=1, connected=False)
    add('empty-replug', 12288, [[192, pull, a], [384, plug, a], [512, pull, x], [640, plug, x]],
        basic, preset=3)
    add('gate', 16384, [[640, mute, 1], [1472, mute, 0], [2048, mute, 1], [3968, mute, 0]],
        [[128, *on], [768, *down], [960, *off], [1600, *two], [2240, *up], [2752, *up2]])
    add('no-gate', 16384, midi=cases['gate']['midi'])
    for name, lose in [('rejoin', False), ('lost-cleanup', True)]:
        add(name, 32768, [[2816, pull, x], [5632, plug, x]],
            [[64, *on], [320, *down], [3072, *off], [3328, *up], [6656, *two], [12032, *up2]],
            lose=lose)
    add('player-gone', 16384, [[1024, pull, a], [1792, plug, a]],
        [[64, *on], [128, *down], [192, *two], [512, *off], [1152, *up], [1856, 128, *on[1:]],
         [1920, *on], [1984, 128, *off[1:]], [2048, *up2], [2176, *zero]])
    add('unison', 16384, [[1024, pull, a], [1920, plug, a]],
        [[128, *on], [192, 1, *on[1:]], [2048, 1, *zero[1:]]])
    add('shared-pedal', 16384, midi=[
        [64,*down],[128,*on],[192,1,*on[1:]],[320,*off],[512,1,*zero[1:]],[1536,*up]])
    add('panic', 16384, [[512, panic, 0], [640,pull,x], [768,plug,x], [1024,resume,0]],
        [[128,*on],[192,*two],[320,*down],[384,*off],[576,*on],[960,*two],[1088,*two],[1600,*up2]])
    # All seven channel voice families, all 16 channels, both release encodings.
    packets = []
    for ch in range(16):
        for i, (status,key,value) in enumerate([(0x90,48+ch,64+ch),(0xa0,48+ch,99),
                                                (0xb0,74,127-ch),(0xc0,42,0),(0xd0,37,0),
                                                (0xe0,7,118),(0x80 if ch%2 else 0x90,48+ch,19 if ch%2 else 0)]):
            packets.append([ch*256 + i*31, ch%2, status+ch,key,value])
    add('channels', 16384, midi=packets)
    add('all-cables', 16384, midi=[[128+i, i, 0x90+i, 60, 85] for i in range(7)] +
        [[256+i, i, 0x80+i, 60, 18] for i in range(7)])
    return cases
