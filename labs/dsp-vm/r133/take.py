"""Capture timing summaries only. No PCM on the host. One bounded run."""
from panel import *
def take(a,name):
    q=msg(a,'tour')
    check(q.startswith('TOUR '),q)
    path=b/(name+'.log')
    lines=[q]
    for i in range(int(r.pairs(q)['count'])):
        row=ask(a,f'mark {i}')
        if i<6 or i==int(r.pairs(q)['count'])-1:print(row)
        lines.append(row)
    path.write_text('\n'.join(lines)+'\n')
def run(a,source,n,name):
    msg(a,'clear')
    try:
        expect(msg(a,f'run {source} {n}'),run=source)
        end=time.monotonic()+(17 if source<=2 else 6)
        while ask(a,'tour').startswith('LIVE'):
            check(time.monotonic()<end,'late')
            pause(.12)
        take(a,name)
        print(ask(a,'load'))
    finally:
        ask(a,'panic',True)
if __name__=='__main__':
    lease()
    with desk("R133") as a:
        expect(ask(a,'id'),build='R133A')
        if len(sys.argv)==2:take(a,sys.argv[1])
        else:run(a,int(sys.argv[1]),int(sys.argv[2]),sys.argv[3])
