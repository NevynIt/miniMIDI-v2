"""One ordered tape per trial, with the original transport faults as inputs."""
import json
from pathlib import Path

OUT = Path("../build-r77")
base = json.loads((OUT / "base/r75/replay.json").read_text())
cases = dict(base["cases"])
pair = cases["pair"]
usb, tdm = 'USB', 'TDM'


def msg(slot, pc, serial, midi, path=tdm, gen=1, op="send", due=0):
    m = dict(slot=slot, op=op, pc=pc, path=path, gen=gen, serial=serial, midi=midi)
    if due:
        m.update(due=due)
    return m


def edit(slot, op):
    return dict(slot=slot, op=op)


def cross(reverse):
    origin, target, gen = (tdm, usb, 2) if reverse else (usb, tdm, 1)
    return [
        msg(2150,1,1,'B0407F',usb), *pair[:2],
        *([edit(2190,'move')] if reverse else []),
        msg(2192,1,3,'803C13',origin,gen,'queue',2205),
        edit(2197,'back' if reverse else 'move'),
        msg(2198,1,4,'B04000',target,gen+1),
        # Same serial as the in-flight off, but outside this link's interval.
        msg(2199,1,3,'803C13',target,gen+1,'arrive'),
        msg(2200,1,4,'B04000',target,gen+1,'arrive'),
        msg(2200,2,3,'904360'), msg(2203,2,4,'803C13'),
        msg(2206,1,3,'803C13',origin,gen,'arrive'),
        msg(2223,2,5,'804300')
    ]


cases["forward"] = cross(False)
cases["reverse"] = cross(True)

# The sender of PC 2's delayed packet is invisible to the receiver. Only
# the later arrivals disclose the gap. These cases also exercise PC 1.
def missing(due):
    return [
        *pair[:4], msg(2240,2,3,'803C13',op='queue' if due else 'drop', due=due),
        msg(2245,2,4,'B04000'), msg(2249,1,4,'904060',tdm,2),
        msg(2255,1,5,'804000',tdm,2),
    ]


cases["deadline"] = missing(2261)
cases["expired"] = missing(2262)
cases["loss"] = missing(0)
cases["burst"] = [
    *pair[:4], msg(2240,2,3,'803C13',op='queue',due=2253),
    *[msg(2244+i,2,n,'B04000') for i,n in enumerate([6,4,7,5,8])],
    msg(2249,1,4,'904060',tdm,2),
    msg(2250,2,4,'B04000',op='arrive'),  # duplicate while full
    msg(2254,2,8,'B04000',op='arrive'),  # explicit retry of refused entry
    msg(2256,1,5,'804000',tdm,2),
]
prefix = [*pair[:3], msg(2200,1,3,'903C00',tdm,2,'queue',2213),
          msg(2202,1,4,'B04000',tdm,2)]
cases["unplug"] = [
    *prefix,edit(2204,'detach'),edit(2205,'attach'),
    msg(2207,1,1,'903C60',tdm,4),msg(2220,1,2,'803C00',tdm,4),
    pair[-1]
]
cases["clear"] = [
    *prefix,edit(2204,'panic'),msg(2204,2,3,'904360',tdm,2),edit(2205,'resume'),
    msg(2206,1,4,'B04000',tdm,2,'arrive'),msg(2207,1,5,'903C60',tdm,4),
    msg(2214,1,3,'903C00',tdm,2,'arrive'),msg(2220,1,6,'803C00',tdm,4)
]
# The same sensor order as overtaken, delivered in order by the wire.
# This is an independent R75 PCM oracle for the corrected stream.
ideal = [
    *cases["overtaken"][:5],dict(cases["overtaken"][5],slot=2253),
    *cases["overtaken"][6:]
]
(OUT / 'replay.json').write_text(json.dumps(dict(
    revision='ordered-1',baseline='10cc08607de48bff67017e72e5bd9d96bbb3f3f3',
    inputs=base['inputs'],hz=base['hz'],framesPerSlot=base['framesPerSlot'],
    slots=base['slots'],start=base['start'],capacity=4,deadlineSlots=16,
    cuts="At a move use the last serial issued on PC 1, including queued or lost sends. Ignore injected arrivals.",
    cases=cases),indent=2)+'\n')
