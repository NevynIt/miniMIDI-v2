"""Offline R102 evidence checks and cross-checks against pinned APC Live."""
from pathlib import Path
import hashlib
import json
import subprocess
import sys
from analyze import fields, need, saved, summary

root=Path(__file__).resolve().parents[1]
folder=root/'build/r102'
proof=saved.parent

def prepare():
    def pinned(name):
        return subprocess.check_output(['git','show','64061fdd9210:labs/apc-emulator/'+name],text=True)
    panel=pinned('performance/panel.hpp')
    music=pinned('performance/music.hpp')
    player=pinned('r101/player.hpp')
    lamp=panel[panel.index('inline int noteAt('):panel.index('struct Rig {')]
    pads=panel[panel.index('  struct DrumPad {'):panel.index('  void fx(int i)')]
    clamp=next(line for line in music.splitlines() if line.startswith('inline int limit('))
    need('constexpr Byte pad[] = {16, 17, 24, 25};' in player,'SHOW mapping')
    (folder/'panel.inc').write_text('namespace reference {\nusing byte=uint8_t;\n'+clamp+'\n'+lamp+
        'struct Panel { int layerPad=-1, drumMode=0;\n'+pads+'};\n}\n')

def verify():
    hashes={
        'alpha':'0022a9f1432a3027f22c56d909c936520ca0ba6127c08af1503577ddd70ed03a',
        'bravo':'a516f275594a37bc2f21eb13240fae981bc065c7c7ea061526c64d00ec086f45'}
    for role,want in hashes.items():
        name=folder/role/(role+'.uf2')
        need(hashlib.sha256(name.read_bytes()).hexdigest()==want,'Not the measured '+role+' UF2')
    raw=(proof/'runs.txt').read_text().split('Additional eight bars')[0].splitlines()
    def read(prefix): return [fields(x) for x in raw if x.startswith(prefix)]
    hosts,devices,loads,keys=map(read,('A ','B ','LOAD ','KEY '))
    data=json.loads(saved.read_text())
    native=[json.loads(line) for line in (folder/'native.txt').read_text().splitlines()]
    need(all(len(series)==6 for series in (hosts,devices,loads,keys,data,native)),'Six takes')
    order=[0,3,4,1,2,5]
    for i,view in enumerate(native):
        j=order[i]
        h,d,l,k,t=hosts[j],devices[j],loads[j],keys[j],data[j]
        need(l==t['load'] and not (l['over'] or l['fail'] or l['missed']),'Load')
        need(h['keys']==112 and h['panel']==80 and k['hits']=='8/8/8/8' and k['knobs']==16,'Route')
        need(k['held']==k['down']==k['pad']==k['pedal']==k['unknown']==0,'Held')
        need(h['completed']==d['completed']==h['ack']==d['ack']==h['rx']==d['tx']==192,'Receipt')
        need(h['drops']==h['stale']==h['miss']==h['badmark']==h['other']==h['rejected']==0,'Delivery')
        need(d['wrong']==d['bad']==d['partial']==d['badmark']==0,'Lamps')
        need(d['txhash']==h['hash']==t['eventHash']=='ae615145','Incoming payload hash')
        need(d['hash']==h['lamps']==t['paintHash'],'Outgoing payload hash')
        need(h['pictures']==d['pictures']==t['pictures']==view['pictures'],'Pictures')
        need(h['done']==h['tx']==192+int(d['lamps'])==192+55*t['pictures'],'Completions')
        need(len(view['events'])==len(t['events'])==192,'Events')
        for q,(event,trace) in enumerate(zip(view['events'],t['events'])):
            s,a,jitter,complete,service,dispatch,rtt=trace
            need(event[:6]==[a,s,complete,rtt,service,dispatch],'Browser path')
            need((event[6]==0 and event[7]==144)==(q%24 in (3,4,5,16,20,22)),'Note index')
        group=[r for row in data if row['refresh']==t['refresh'] for r in row['events']]
        need(view['rt95']==summary(r[6] for r in group)[1],'RTT percentile')
        need(view['in95']==summary(r[3] for r in group)[1],'Delivery percentile')
    hub=(proof/'hub.txt').read_text()
    need(hub.count('NODE a=7 hub=0 port=0 speed=0 vid=2109 pid=2822')==3,'Topology')
    need(hub.count('POOL 7:80/64 7:81/1 1:80/64 2:80/64 3:80/64 3:01/64 3:81/64')==3,'Endpoints')
    need(hub.count('POOL 7:00/64')==1,'Startup miss')
    faults=(proof/'faults.txt').read_text()
    need(faults.count('Fresh phrase passed')==4 and faults.count('OK detached')==3,'Recovery')
    need('drops=1 stale=32' in faults and 'stale=0 rejected=1' in faults,'Pressure')
    end=(proof/'release.txt').read_text()
    for marker in ('mode=app build=Halo104','host=0 speaker=0 audio_oe=0 sd=0','playing=0 panic=1',
                   'P1 20/20','P4 20/20','B up=0 cut=0 mounts=2 unmount=0 running=0 tx=0',
                   'slot=0 active=0','queued=0 pending=0','oe=00000000 pulls=00000000'):
        need(marker in end,'Handback '+marker)
    need(not any(key in (root/'build/model.js').read_bytes() for key in
                 (row['uid'].encode() for row in json.loads((folder/'rig.json').read_text())['installed'].values())),
         'A board ID leaked into the public model')
    print('R102 verified both measured images, USB tree, six runs, 1152 rows, fault recovery and silent handback.')
if __name__=='__main__':
    if sys.argv[1:]==['prepare']: prepare()
    else: verify()
