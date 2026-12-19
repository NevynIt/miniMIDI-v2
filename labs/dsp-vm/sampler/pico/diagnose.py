from perform import *

with run() as port:
    stage(port, BUILD / "bank2.mmi")
    print(request(port, "speed"))
    for mode in [0, 1]:
        print(request(port, f"burst {mode}"))
        for bank, key in [(0, 60), (1, 75)]:
            for flags in [7, 1, 0, 3, 7]:
                play(port, bank, key, 1, 640, flags)
        play(port, 0, 60, 1, 1125, 15)
        for k in [2, 3, 4, 6, 8]:
            play(port, 0, 60, k, 640, 3)
    print(request(port, "stats"))
