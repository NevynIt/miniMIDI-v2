"""One private choice per trial. Only Charlie's PCM crosses into the listener."""
import hashlib
import json
import secrets
import subprocess

choices=list(range(8))*4
secrets.SystemRandom().shuffle(choices)
answers=[]
for choice in choices:
    wet=subprocess.check_output(['build/reflection'],input=f'{choice}\n'.encode())
    assert len(wet)==384000
    windows=[wet[k:k+48000] for k in range(0,len(wet),48000)]
    assert all(not any(w[:24000]) and not any(w[43200:]) for w in windows)
    assert sum(map(any,windows))==7
    heard=int(subprocess.check_output(['build/blind'],input=wet))
    answers.append((heard,hashlib.sha256(wet).hexdigest()))
# Stop. No choices have been given to the listener. Compare only now.
rows=[dict(omitted=c,inferred=a,return_sha256=h) for c,(a,h) in zip(choices,answers,strict=True)]
print(json.dumps(dict(trials=len(rows),correct=sum(c==a for c,(a,h) in zip(choices,answers)),after_stop=rows),indent=2))
assert all(t['omitted']==t['inferred'] for t in rows)
