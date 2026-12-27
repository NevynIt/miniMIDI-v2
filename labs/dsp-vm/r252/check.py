from audit import *
from itertools import product

verify()
out=Path('out')
out.mkdir(exist_ok=True)
events=[bytes(x) for x in [(144,60,99),(128,60,0),(176,1,1),(144,60,0)]]
cases=[((),0,0),((),1,0),((),2048,1),((),2048,0)]
for n in range(1,5):
    cases.extend((tuple([e]*n),0,0) for e in events)
cases.extend((tuple(es),2048,1) for es in product(events[:3],repeat=4))
report={}
for path in sorted((ROOT/'out').glob('*.json')):
    im=json.loads(path.read_text())
    code=decode(path.with_suffix('.elf'))
    plan=graph(code,im)
    seen,calls,cuts=plan
    # Each function is invoked once. In each DAG segment a PC can occur once.
    def owner(pc):
        return max((im['symbols'][k]-1,k) for k in ENTRIES if im['symbols'][k]-1<=pc)[1]
    nodes=Counter(map(owner,seen))
    bounds={k:n*(1+sum(limit for (a,b),limit in cuts.items() if owner(a)==k))
            for k,n in nodes.items()}
    cap=sum(bounds.values())
    def replay(case):
        args=case[0],case[1],case[2]
        return run(im,code,plan,*args,cap=cap)
    trials=[]
    coverage=set()
    for case in cases:
        trace=replay(case)
        coverage.update(trace['pcs'])
        trials.append(trace['instructions'])
    idx=trials.index(max(trials))
    trace=replay(cases[idx])
    assert trace==replay(cases[idx])
    result=dict(image_sha256=sha(path),model=im['cpu'],mode=im['mode'],base=im['base'],
                counts=trials,observed=max(trials),instruction_cap=cap,per_function=bounds,
                executed=len(coverage),reachable=len(seen),unseen=sorted(seen-coverage),
                cycle_bound=None,strict=False,peak_case=idx,
                cuts=[[a,b,n] for (a,b),n in cuts.items()],calls=list(calls.items()))
    report[path.stem]=result
    print(path.stem,result['observed'],cap,len(coverage),len(seen),trace['stack'])
    (out/(path.stem+'.json')).write_text(json.dumps(trace,separators=(',',':'))+'\n')


def reject(label,fn,reason):
    try:fn()
    except (ValueError,u.UcError) as err:
        print(label,'rejected',err)
        assert reason in str(err)
        return
    raise AssertionError(label)

entry=im['symbols']['port234']-1
for op,arg,reason in [('b',hex(entry),'unbounded'),('bl',hex(entry),'recursion'),('blx','r3','unknown')]:
    reject(op,lambda:graph({**code,entry:(entry+2,op,arg)},im),reason)
reject('workload',lambda:run(im,code,plan,events*2,0,0),'event cap')
reject('watchdog',lambda:run(im,code,plan,[],0,0,cap=30),'instruction cap')
path=next((ROOT/'out').glob('*context*.json'))
im=json.loads(path.read_text());code=decode(path.with_suffix('.elf'));plan=graph(code,im)
reject('flash',lambda:run(im,code,plan,[],0,0,flash=True),'outside declared SRAM')
result=dict(format='miniMIDI.audit/1',unicorn=u.__version__,provider=PIN,
            cases=[[[e.hex() for e in es],level,gate] for es,level,gate in cases],images=report)
(out/'report.json').write_text(json.dumps(result,sort_keys=True,indent=1)+'\n')
bundle={}
for name,meta in report.items():
    trace=json.loads((out/(name+'.json')).read_text())
    bundle[name]=dict(meta=meta,trace=trace)
Path('audit252.html').write_text(Path('page.in').read_text().replace('TRACE_DATA',json.dumps(bundle,separators=(',',':'))))
