"""Offline R123 acceptance checks on the recorded board replies."""
from pathlib import Path
import re

root = Path(__file__).resolve().parent / "results"
totals = dict.fromkeys("ABC", 0)
ages = dict.fromkeys("ABC", 0)
generations = {}
previous_jobs = int((root / "12309.txt").read_text().split("jobs=")[1].split()[0])


def fields(line):
    return dict(re.findall(r"(\w+)=([^ ]+)", line))


for take in range(12310, 12316):
    lines = (root / f"{take}.txt").read_text().splitlines()
    blocks = 2800 if take in (12313, 12314) else 16000
    votes = [line.split()[1:] for line in lines if line.startswith("state Q ")]
    final, = [line.split() for line in lines if line.startswith("Q ") and " panic " in line]
    assert len(final) == 31 and int(final[1]) == blocks - 1 and int(final[30]) == take
    assert final[18:20] == ["0", "0"]  # publish/dry failures, clips
    for role, index in zip("ABC", (26, 27, 28)):
        i, = [i for i, line in enumerate(lines) if line.startswith(f"R144 {role} gen=")]
        idle, end, timing, work = map(fields, lines[i:i+4])
        assert idle["running"] == idle["oe"] == "0"
        assert idle["gen"] == work["gen"] == final[index] == generations.setdefault(role, final[index])
        assert end["run"] == str(take) and work["revision"] == final[2]
        assert end["late"] == end["flags"] == end["rejects"] == "0"
        assert timing["over750"] == timing["missed"] == "0"
        assert int(timing["service"]) <= 750 and int(timing["age"]) < 1000
        ages[role] = max(ages[role], int(timing["age"]))
        stopped = take == 12311 and role == "C"
        count = 2989 if stopped else blocks
        assert end["state"] == ("3" if stopped else "2")
        assert end["blocks"] == f"{count}/{blocks}"
        totals[role] += count
        if role == "A":
            monitor = fields(lines[i+4])
            assert monitor["dry"] == ("8c297529" if blocks == 16000 else "f0338daa")
            assert int(work["work"]) == blocks
        else:
            returned = int(final[16 if role == "B" else 17])
            assert int(work["work"]) >= returned
    d = fields(lines[-1])
    assert int(d["boot"], 16) == int(final[20]) == generations.setdefault("D", int(final[20]))
    assert d["bad"] == d["oe"] == "0"
    assert int(d["jobs"]) - previous_jobs == int(final[15])
    previous_jobs = int(d["jobs"])
    if take in (12310, 12315):
        assert any(q[2] == "2" and q[6:10] == ["applied","3","3","2"] for q in votes)
        assert any(q[2] == "3" and q[6:11] == ["applied","15","15","14","1"] and q[14]=="3" for q in votes)
        assert any(q[2] == "3" and q[6] == "stale" for q in votes)
        assert any(q[2] == "3" and q[6:9] == ["missing","15","11"] and q[13]=="1" for q in votes)
        assert any(q[2] == "4" and q[6:11] == ["applied","15","15","14","0"] and q[14]=="3" for q in votes)
        assert all(int(x) > 0 for x in monitor["soloPeaks"].split(","))
        assert final[15] == "8" and votes[-1][29] != votes[-2][29]
        assert int(votes[-1][1]) - int(votes[-2][1]) > 250
    elif take == 12311:
        assert "abort OK stopped C" in lines
        assert [fields(line)["oe"] for line in lines if line.startswith("panel ")] == ["20","0"]
        assert final[2] == "2" and final[7:9] == ["15","11"]
        assert votes[-3][17] == final[17] and int(votes[-3][16]) < int(final[16])
        assert int(monitor["bypass"]) == 12532
    elif take == 12312:
        assert final[15:18] == ["0"] * 3 and int(final[29]) == int(monitor["dry"], 16)
    else:
        assert final[2:4] == ["2","1"] and final[7:9] == ["15","15"]
    print(take, "dry", monitor["dry"], "D replies", final[15])
print("Passed", totals, "max age in us", ages)
