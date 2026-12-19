"""Offline R13 replay. Use integer millionths of a byte and microseconds."""
import csv
from math import ceil
from pathlib import Path

ROOT = Path(__file__).resolve().parent
UNIT = 10**6
PAGE = 2048 * UNIT


def traces():
    groups = {}
    with (ROOT / 'trace.csv').open() as f:
        for row in csv.DictReader(f):
            key = row['source'], int(row['streams'])
            values = groups.setdefault(key, [])
            assert int(row['request']) == len(values) and int(row['us']) > 0
            values.append(int(row['us']))
    assert set(groups) == {(s, n) for s in ('sf2', 'wav') for n in (0, 1, 2, 4, 8)}
    assert all(len(v) == 1024 for v in groups.values())
    return groups


def replay(times, n, rate, kib):
    capacity = kib * 1024 * UNIT
    fill = [capacity] * n
    low = capacity
    clock = empty = missing = area = 0
    first = None
    for i, duration in enumerate(times):
        slot = i % n
        # Wait until this stream has space for one complete page.
        need = fill[slot] + PAGE - capacity
        dt = max(0, (need + rate - 1) // rate) + duration
        for j, start in enumerate(fill):
            end = start - dt * rate
            if end < 0:
                when = clock + start / rate
                first = when if first is None else min(first, when)
                empty += int(start > 0)
                missing -= end
                area += start * (start / rate) / 2
                end = 0
            else:
                area += dt * (start + end) / 2
            fill[j] = end
            low = min(low, end)
        clock += dt
        fill[slot] += PAGE
        assert fill[slot] <= capacity
    assert sum(fill) == n * capacity + len(times) * PAGE - n * clock * rate + missing
    return (clock, low // UNIT, round(area / (clock * n * UNIT), 2), empty,
            round(missing / rate, 2), '' if first is None else round(first, 2))


def main():
    with (ROOT / 'latency.csv').open('w') as a, (ROOT / 'buffers.csv').open('w') as b:
        lat = csv.writer(a, lineterminator='\n')
        buf = csv.writer(b, lineterminator='\n')
        lat.writerow('source streams p50_us p95_us p99_us p999_us max_us over2ms Bps'.split())
        buf.writerow(('source streams bytes_per_frame pitch KiB_each demand_Bps mean_supply_ok '
                      'elapsed_us min_B avg_B underruns missing_stream_us first_empty_us').split())
        for (src, n), times in traces().items():
            ordered = sorted(times)
            supply = len(times) * PAGE // sum(times)
            lat.writerow([src, n, *(ordered[ceil(p * len(times))-1] for p in (.5,.95,.99,.999,1)),
                          sum(t > 2000 for t in times), supply])
            if not n:
                continue
            for width in (4, 6):
                for pitch in (.5, 1, 2):
                    rate = int(48000 * width * pitch)
                    for kib in (4, 8, 16, 32, 1024):
                        buf.writerow([src, n, width, pitch, kib, n*rate, int(n*rate <= supply),
                                      *replay(times, n, rate, kib)])


if __name__ == '__main__':
    main()
