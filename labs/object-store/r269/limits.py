import csv
with open('golden.csv') as f:
    rows=[tuple(map(int,r)) for r in list(csv.reader(f))[1:]]
assert len(rows)==8640
print("Smallest ring in blocks at 0, 8, 32 deferred ticks (- means none through 256)")
for mode in range(3):
    for gap in (0,15,30,45,60,61,90,120):
        sizes=[min((c for m,g,d,c,n,_ in rows if (m,g,d)==(mode,gap,skip) and n==0),default='-') for skip in (0,8,32)]
        print(['read','write','slow'][mode],gap,*sizes)
for mode,gap,skip,cap,misses,_ in rows:
    if mode<2:
        expected=max(0,16+gap+skip+9-cap)
        assert misses==(expected if mode==0 else int(expected>0)),(mode,gap,skip,cap,misses)
print("PASS two-turn reserve rule across 5760 trials")
