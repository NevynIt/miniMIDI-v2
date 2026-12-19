"""Read only allocation boundaries and format metadata from a fragmented bank."""

from metadata import *

if __name__ == "__main__":
    with run() as port:
        cid = mount(port)
        check(request(port, "speed").startswith("spi="), "SPI")
        num = int(sys.argv[1])
        stored, files = json.loads((BUILD / "inventory.json").read_text())
        check(cid == stored, "Media changed")
        ends = request(port, "breaks " + list(files)[num]).split()
        check(ends[-1] == "end", "Invalid extent list")
        print("file offsets", ends)
        (BUILD / "edges.json").write_text(json.dumps(list(map(int, ends[:-1]))))
        select(port, cid, [num], "fragment.json")
