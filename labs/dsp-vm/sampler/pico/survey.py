"""Read the FAT extent map only, with no names or addresses in the report."""

from rig import *
import collections


def survey(port, cid):
    previous, files = json.loads((BUILD / "inventory.json").read_text())
    check(cid == previous, "Media changed")
    result = {}
    for i, path in enumerate(files):
        if not path.lower().endswith((".wav", ".sf2", ".dspreset")):
            continue
        row = request(port, "layout " + path)
        if row == "skip":
            continue
        count, readonly = map(int, row.split())
        result[i] = [path.split(".")[-1].lower(), count, readonly, files[path]]
    print(
        "map", collections.Counter((row[0], row[1], row[2]) for row in result.values()), flush=True
    )
    (BUILD / "map.json").write_text(json.dumps(result))


if __name__ == "__main__":
    with run() as port:
        survey(port, mount(port))
        print(request(port, "stats"))
