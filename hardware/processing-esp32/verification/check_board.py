"""Audit the stack geometry, power selector, fabrication, and USB routes with KiCad Python."""

import collections
import heapq
import json
import math
from pathlib import Path

import pcbnew as pcb


HERE = Path(__file__).resolve().parent
ESP = HERE.parent / "miniMIDI_Processing_ESP32_A1.kicad_pcb"
A3 = HERE.parents[1] / "processing" / "miniMIDI_Processing_A3.kicad_pcb"
STACK = {"J100", "J101", "J102", "J103", "H1", "H2", "H3", "H4"}


def xy(vector):
    return pcb.ToMM(vector.x), pcb.ToMM(vector.y)


def vector(point):
    return pcb.VECTOR2I(*(pcb.FromMM(value) for value in point))


def footprint_map(board):
    return {f.GetReference(): f for f in board.GetFootprints()}


def stack_pins(board):
    result = {}
    for ref, footprint in footprint_map(board).items():
        if ref not in STACK:
            continue
        for pad in footprint.Pads():
            net = pad.GetNetname()
            if ref == "J103" and pad.GetNumber() == "10":
                assert net == "HEIGHT_NEXT0" or net.startswith("unconnected-")
                net = "(floating)"
            result[(ref, pad.GetNumber())] = {
                "net": net,
                "side": footprint.GetLayerName(),
                "angle": footprint.GetOrientationDegrees(),
                "center": xy(pad.GetPosition()),
                "copper_size": xy(pad.GetSize()),
                "hole_size": xy(pad.GetDrillSize()),
            }
    return result


def power_selector(board):
    nets = {(ref, pad.GetNumber()): pad.GetNetname()
            for ref, footprint in footprint_map(board).items() for pad in footprint.Pads()}
    stack, common, usb = (nets["JP1", pin] for pin in ("1", "2", "3"))
    assert (stack, common, usb) == ("+5V_STACK", "+5V_SELECTED", "USB_VBUS")
    assert all(nets[ref, pin] == stack for ref in ("J100", "J102") for pin in ("13", "14"))
    assert all(nets["J1", pin] == usb for pin in ("A4", "A9", "B4", "B9"))
    assert all(nets[key] == common for key in (("C1", "1"), ("U2", "1"), ("U2", "3")))
    assert nets["U2", "6"] == nets["U3", "3"] == "+5V_LOCAL"
    return {"JP1_pin_nets": {"1": stack, "2": common, "3": usb},
            "stack_shunt_pins": [1, 2], "standalone_USB_shunt_pins": [2, 3]}


def point_on_segment(p, start, end):
    length = math.dist(start, end)
    if not length:
        return False
    excess = abs(math.dist(start, p) + math.dist(p, end) - length)
    cross = abs((end[0] - start[0]) * (p[1] - start[1]) - (end[1] - start[1]) * (p[0] - start[0]))
    return excess < 1e-5 and cross / length < 1e-5


def usb_path(board, net_name, a, b):
    tracks = []
    vias = []
    points = collections.defaultdict(set)
    front, inner = pcb.F_Cu, pcb.In2_Cu
    for item in board.GetTracks():
        if item.GetNetname() != net_name:
            continue
        if isinstance(item, pcb.PCB_VIA):
            point = xy(item.GetPosition())
            vias.append(point)
            for layer in (front, inner):
                points[layer].add(point)
        else:
            start, end, layer = xy(item.GetStart()), xy(item.GetEnd()), item.GetLayer()
            points[layer].update((start, end))
            tracks.append((start, end, layer))
    for point in (a, b):
        points[front].add(point)
    graph = collections.defaultdict(list)

    def connect(first, second, planar, vertical):
        graph[first].append((second, planar, vertical))
        graph[second].append((first, planar, vertical))

    for start, end, layer in tracks:
        on_track = sorted((p for p in points[layer] if point_on_segment(p, start, end)),
                          key=lambda p: math.dist(p, start))
        for first, second in zip(on_track, on_track[1:]):
            connect((first, layer), (second, layer), math.dist(first, second), 0)
    for point in vias:
        # L1 to L3 via barrel length from the 7628 stackup.
        connect((point, front), (point, inner), 0, 1.311)
    pending = [(0.0, 0.0, 0.0, (a, front))]
    done = set()
    while pending:
        score, planar, vertical, current = heapq.heappop(pending)
        if current == (b, front):
            return {"planar_mm": round(planar, 4), "via_barrel_mm": round(vertical, 4),
                    "total_mm": round(score, 4)}
        if current in done:
            continue
        done.add(current)
        for next_point, length, elevation in graph[current]:
            if next_point not in done:
                heapq.heappush(pending, (score + length + elevation, planar + length,
                                         vertical + elevation, next_point))
    raise RuntimeError(f"Open USB path for {net_name} from {a} to {b}")


def reference_coverage(board):
    ref = next(zone for zone in board.Zones()
               if zone.GetLayer() == pcb.In1_Cu and zone.GetNetname() == "GND")
    copper = ref.GetFilledPolysList(pcb.In1_Cu)
    result = {}
    for net in ("USB_CONN_P", "USB_CONN_N", "USB_PHY_P", "USB_PHY_N"):
        samples = []
        for t in board.GetTracks():
            if (isinstance(t, pcb.PCB_VIA) or t.GetLayer() != pcb.F_Cu or t.GetNetname() != net
                or t.GetWidth() != pcb.FromMM(0.23)):
                continue
            start, end = xy(t.GetStart()), xy(t.GetEnd())
            steps = max(1, math.ceil(math.dist(start, end) / 0.05))
            for n in range(steps):
                ratio = (n + 0.5) / steps
                p = tuple(a + (b - a) * ratio for a, b in zip(start, end))
                if net.startswith("USB_CONN") and not (7.74 <= p[1] <= 10.775):
                    continue
                samples.append((p, copper.Contains(vector(p), -1, 0, True)))
        points = len(samples)
        assert points
        misses = [tuple(round(x, 3) for x in p) for p, ok in samples if not ok]
        result[net] = {"samples": points, "on_ground_reference": points - len(misses),
                       "local_clearances_mm": misses}
    return result


def main():
    board = pcb.LoadBoard(str(ESP))
    original = pcb.LoadBoard(str(A3))
    assert stack_pins(board) == stack_pins(original)
    outline = [d for d in board.GetDrawings() if d.GetLayer() == pcb.Edge_Cuts]
    points = [xy(p) for d in outline for p in (d.GetStart(), d.GetEnd())]
    widths = [round(max(values) - min(values), 3) for values in zip(*points)]
    assert widths == [69.8, 50.0]
    pads = {(f.GetReference(), p.GetNumber()): xy(p.GetPosition())
            for f in board.GetFootprints() for p in f.Pads()}
    vias = [item for item in board.GetTracks() if isinstance(item, pcb.PCB_VIA)]
    assert all(v.GetViaType() == pcb.VIATYPE_THROUGH for v in vias)
    via_sizes = sorted({(pcb.ToMM(v.GetWidth(pcb.F_Cu)), pcb.ToMM(v.GetDrillValue())) for v in vias})
    assert all(w >= 0.65 and d >= 0.30 and round((w - d) / 2, 6) >= 0.175 for w, d in via_sizes)
    smd_sides = sorted({f.GetLayerName() for f in board.GetFootprints() if f.GetAttributes() & pcb.FP_SMD})
    assert smd_sides == ["F.Cu"]
    paths = {}
    for side in ("A", "B"):
        for polarity, socket_pad, series, module_pad in (("P", "6", "R2", "14"), ("N", "7", "R3", "13")):
            first = usb_path(board, f"USB_CONN_{polarity}", pads[("J1", side + socket_pad)], pads[(series, "1")])
            second = usb_path(board, f"USB_PHY_{polarity}", pads[(series, "2")], pads[("U1", module_pad)])
            paths[f"{side}{polarity}"] = {"connector_to_resistor": first, "resistor_to_module": second,
                                        "total_mm": round(first["total_mm"] + second["total_mm"], 4)}
    data = {
        "outline_mm": widths,
        "identical_stack_and_mounting_pads": len(stack_pins(board)),
        "power_selector": power_selector(board),
        "surface_mount_layers": smd_sides,
        "plated_through_vias": len(vias),
        "via_diameter_and_drill_mm": via_sizes,
        "usb_paths": paths,
        "usb_path_skew_mm": {side: round(abs(paths[side+"P"]["total_mm"] - paths[side+"N"]["total_mm"]), 4)
                             for side in ("A", "B")},
        "usb_ground_reference_projection": reference_coverage(board),
    }
    print(json.dumps(data, indent=2))


if __name__ == "__main__":
    main()
