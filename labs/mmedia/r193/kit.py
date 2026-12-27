"""Fresh exports only. The approval digest binds the complete input tree and recipe."""
import argparse

import json
from pathlib import Path
import subprocess
import tempfile
import pack187 as pack

def digest(tree):
    return pack.sha(json.dumps([(k, None if v is None else pack.sha(v))
                               for k,v in sorted(tree.items())]).encode())

def sequence(session, block, default, tempo):
    from rhythm import pattern
    p = pattern(session, block)
    if not (40 <= tempo <= 240 and 0 <= default < 128 and p[257] <= p[256] < 32):
        raise ValueError('unsupported selection')
    tick = 48000*60/(tempo*24)
    events = []
    for step in range(p[257], p[256]+1):
        pitch, gate, mask, velocity, prob, flip, _, _ = p[step*8:step*8+8]
        if mask > 63:
            raise ValueError('unknown hit mask')
        for bit in range(6):
            if mask & (1 << bit):
                events.append(dict(slot=default, flip=flip, pitch=pitch-72, velocity=velocity,
                                   at=round(((step-p[257])*6+bit)*tick),gate=round(gate*tick)))
    return events

def preview(tree, recipe, recording=None):
    target = recipe['target']
    n = pack.frames(tree[target])
    prefix = target.rsplit('/',1)[0]+'/'
    sources = {}
    for item in pack.inventory(tree):
        if item['kind']=='wav' and item['path'].startswith(prefix):
            slot = item['slot']
            if slot in sources:
                raise ValueError('duplicate slot')
            sources[slot] = tree[item['path']]
    if 'session' in recipe:
        data = tree[recipe['session']]
        hits = sequence(data,recipe['block'],recipe['default'],data[52])
    else:
        hits = recipe['events']
    skipped=sum(e.get("at",0)>=n for e in hits)
    hits=[e for e in hits if e.get("at",0)<n]
    if recording is not None:
        pack.frames(recording)
        if hits!=[{"slot":0}]:
            raise ValueError("use only slot 0 for an external recording")
        sources={0:recording}
    if 'frames' in recipe:
        raise ValueError('destination length is fixed')
    with tempfile.TemporaryDirectory() as tmp:
        d=Path(tmp)
        for key,data in sources.items():
            (d/f'{key}.wav').write_bytes(data)
        (d/'plan').write_text(json.dumps(dict(events=hits,frames=n)))
        metrics=json.loads(subprocess.check_output(['node',Path(__file__).with_name('run.mjs'),
                          d,d/'plan',d/'out']))
        result=(d/'out').read_bytes()
    after=pack.replace(tree,target,result)
    assert result[:44]==tree[target][:44] and all(after[k]==v for k,v in tree.items() if k!=target)
    info=dict(output=digest(after),skipped=skipped,recording=pack.sha(recording) if recording else None,base=digest(tree),recipe=recipe,frames=n,hits=len(hits),span=[44,len(result)],
              original=pack.sha(tree[target]),replacement=pack.sha(result),
              potential_trim=max(0,metrics['tail']-n),minimum_pad=max(0,n-metrics['tail']),
              losses='Mono 48k S16. Slot audio replaced for ALL references. Pitch, FX, envelopes and event choices baked. Hard saturation possible. No editable mappings, loops or layers in WAV. Session mode assumes pitch 72, six ticks, straight forward, ignores probability, sync, swing, automation and FX.')
    return after,info,pack.sha(json.dumps(info,sort_keys=True).encode())

def save(after,info,token,dest):
    if digest(after)!=info["output"] or pack.sha(json.dumps(info,sort_keys=True).encode())!=token:
        raise ValueError('review the current preview first')
    pack.write(after,dest)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('archive')
    p.add_argument('recipe',type=Path)
    p.add_argument('--new')
    p.add_argument("--recording",type=Path)
    p.add_argument('--accept')
    args=p.parse_args()
    after,info,token=preview(pack.read(args.archive),json.loads(args.recipe.read_text()),args.recording.read_bytes() if args.recording else None)
    print(json.dumps(info,indent=2),token)
    if args.new:
        save(after,info,args.accept,args.new)
