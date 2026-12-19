"""Local read-only inventory. Never publish this private, card-specific manifest."""

import collections
from rig import *

with run() as port:
    cid = mount(port)
    todo = ["miniMIDI"]
    entries = {}
    while todo and len(entries) < 20000:
        folder = todo.pop()
        for type, size, name in list(directory(port, folder)):
            path = folder + "/" + name
            if (
                type == "D"
                and (
                    folder != "miniMIDI"
                    or "sampl" in name.lower()
                    or "sf2" in name.lower()
                    or "decent" in name.lower()
                )
                and path.count("/") < 10
            ):
                todo.append(path)
            elif type == "F" and name.rsplit(".", 1)[-1].lower() in (
                "sf2",
                "dspreset",
                "wav",
                "aif",
                "aiff",
                "sf3",
            ):
                entries[path] = size
    out = BUILD / "inventory.json"
    out.write_text(json.dumps([cid, entries]))
    out.chmod(0o600)
    print(collections.Counter(p.rsplit(".", 1)[-1].lower() for p in entries))
    print("bytes", sum(entries.values()))
