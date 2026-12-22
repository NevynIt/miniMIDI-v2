"""Export only aggregate measurements, never device identities, paths or captures."""
from pathlib import Path
import hashlib,json

lab=Path(__file__).resolve().parents[1]
folder=lab/'build/proof110'
def lines(name,pattern):
    return [s for s in (folder/name).read_text().splitlines() if s.startswith(pattern)]
def select(line,fields):
    pairs=dict(p.split('=',1) for p in line.split() if '=' in p)
    def value(key):
        v=pairs[key]
        return int(v) if v.isdigit() and key not in ('hash','crc','prefix','keys') else v
    return {k:value(k) for k in fields.split()}
def clean(p):
    for k in ('failed','missing','starved','dropped','clipped','steals','unmapped','refused'):
        assert p[k]==0,(k,p)
    return p
def pcm(line):
    return clean(select(line,'ms notes hits pads pc sim nz stereo peak hash first max late active high tail pedal held last unmapped refused missing starved clipped steals dropped read worst failed irq over fail'))
def iso(line):
    v=select(line,'mode alt mute frames tx music l r hash under dma misses low rx closefail')
    for k in ('mode','alt','under','dma','misses','rx','closefail'):assert v[k]==0,(k,v)
    return v
def ui(line):
    return select(line,'id ord zones full bytes warn us sectors phase error row depth faults prefix')
def band(line):
    return select(line,'flash verified usb romhits usbhits playing show frame done crc held active')
def delta(line):
    return select(line,'enabled bound asked accepted faults ons offs keys turn')
out={'uf2_sha256':hashlib.sha256((lab/'artifacts/APC-Live-R110-weact_r80.uf2').read_bytes()).hexdigest()}
out['catalog']=select(lines('install','SCAN')[0],'total sf ds wav kept skip over us io errors')
assert lines('audit','R140')==['R140 files=5']
out['prepared_matching_files']=5
out['restart']=[]
for i in range(5):
    def get(prefix):return lines('reboot',prefix)[i]
    b=band(get('BAND'))
    assert b['crc']==['2e57a821','cdca5ba3','2e57a821','2d32d67c','00000000'][i]
    out['restart'].append(dict(panel=select(get('PANEL'),'mode drops stale tx completed retry'),
        tree=select(get('TREE'),'configs joins host audio_oe sd_oe'),band=b,delta=delta(get('DELTA')),
        bars=get('BARS').split()[1:],pcm=pcm(get('PCM')),card=iso(get('ISO'))))
out['kick_peaks']=json.loads(lines('live','KICK')[0].split(' ',1)[1])
out['controls']=[select(s,'master slot scene drops') for s in lines('live','PANEL')]
out['library']=[]
for i,s in enumerate(lines('library','UI')):
    out['library'].append(dict(selection=ui(s),short=pcm(lines('library','PCM')[i*2]),
                               long=pcm(lines('library','PCM')[i*2+1])))
out['handover']=[pcm(line) for line in lines('switch','PCM')]
out['oled_changed_pixels']=list(map(int,lines('camera','OLED pixels')[0].split()[2:]))
out['local']=dict(iso=iso(lines('local','ISO')[0]),delta=delta(lines('local','DELTA')[0]),
                  band=band(lines('local','BAND')[0]),pcm=pcm(lines('local','PCM')[0]))
out['mixed']={}
for s in lines('mixed',('CASE','ISO','PCM')):
    if s.startswith('CASE'):
        case=s.split()[1]
        entry=out['mixed'][case]={}
    elif s.startswith('ISO'):entry.setdefault('iso',iso(s))
    else:entry.setdefault('pcm',pcm(s))
out['lamps']=[select(s,'tx lamps pictures bad completed badmark') for s in lines('mixed','B up=')]
out['final']={}
for prefix,keys in [('TREE','configs sim apc host audio_oe sd_oe'),('UI','faults panic'),
                    ('BAND','library flash verified usb playing show held active'),
                    ('ISO','mode alt mute rx tx closefail'),('PCM','ms nz peak active pedal held tail read'),
                    ('SCAN','mounted complete errors'),('B up=','up cut tx audio_oe running')]:
    out['final'][prefix.split()[0]]=select(lines('handback',prefix)[-1],keys)
assert 'SWD deselected, bridges off, output enables and pulls clear' in (folder/'idle').read_text()
out['final']['probe']=select(lines('idle','OK STATUS')[-1],'slot active queued pending')
# Keep the public download limited to musical measurements.
public={'build':'R110 rev 6','sample_rate_hz':48000,'block_frames':48,'takes':[],'presets':[]}
for name,take in [('Local cue',out['local']),('Native panel',out['mixed']['show'])]:
    public['takes'].append(dict(name=name,music_packets=take['iso']['music'],
        minimum_queue_blocks=take['iso']['low'],underruns=take['iso']['under'],
        missed_frames=take['iso']['misses'],worst_render_us=take['pcm']['max'],
        renders_over_1ms=take['pcm']['late'],packet_digest=take['iso']['hash']))
for name,s in zip(('SoundFont','Decent Sampler','Prepared Loop','Prepared Small'),out['library']):
    public['presets'].append(dict(name=name,preparation_us=s['selection']['us'],
        preload_bytes=s['selection']['bytes'],short_additional_bytes=s['short']['read'],
        held_additional_bytes=s['long']['read'],short_peak=s['short']['peak'],held_peak=s['long']['peak']))
(lab/'web/r135/travel.json').write_text(json.dumps(public,indent=2)+'\n')
print(json.dumps(out,indent=2))
