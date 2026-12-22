"""One physical port. One batch at a time. Export only the numeric workload."""
import csv,json,sys
from pathlib import Path
from port import board,identity,require,ask,live,params,gate
fields='rep,load,kind,step,op,offset,requested,bytes,us,driver_us,span_us,gap_us,blocks,missed,error'.split(',')
def rows(p,meta,output,rep,load):
    count=int(meta['rows'])
    require(0<count<=288,'Invalid row count')
    for start in range(0,count,8):
        chunk=ask(p,'rows138 '+str(start)).split(';')
        require(len(chunk)==min(count-start,8),'Incomplete row block')
        for i,line in enumerate(chunk):
            row=line.split(',')
            require(len(row)==11 and row[0].isalpha() and all(x.isdecimal() for x in row[1:]),'Malformed trace')
            output.writerow([rep,load,meta['kind'],start+i]+row)
def collect(folder,mode):
    live()
    before=json.loads((folder/'identity.json').read_text())
    stage=mode=='save'
    require(mode in ('save','verify','run'),'Unknown operation')
    with board.console() as p, (folder/(mode+'.csv')).open('x') as out:
        app='Save138' if stage else 'Files138'
        identity(p,app)
        output=csv.writer(out,lineterminator='\n');output.writerow(fields)
        def run(request,rep=0,load=0):
            line=ask(p,request,75)
            data=params(line)
            print(line.split()[0], ' '.join(k+'='+v for k,v in data.items() if k not in ('vol','cid')))
            if 'rows' in data and int(data['rows']):
                rows(p,data,output,rep,load)
                out.flush()
            require(data.get('ok')=='1','Operation failed, stop here')
            return data
        try:
            state=run('start138')
            require(all(state[k]==before[k] for k in ('cid','capacity','spi','cpu')),'Unexpected card')
            if mode!='run':
                run('wav138')
                fat=run('audit138' if stage else 'post138')
                require(all(fat[k]==before[k] for k in ('vol','sectors','cluster','flags')) and
                        fat['clean']=='1' and fat['free']==fat['hint'] and
                        int(fat['free'])==int(before['free'])-(0 if stage else int(before['need'])),'Volume changed')
            if stage:
                require(fat['slot']=='1' and fat['need']==before['need'],'No destination')
                live()
                with (folder/'attempted').open('x') as marker:
                    marker.write('No automatic retries.\n')
                data=run((folder/'private').read_text())
                require(data.get('crc')=='3dd9c870','Save CRC mismatch')
            elif mode=='verify':
                run('bench138 7 0')
                phrase=run('phrase138')
                require(phrase['crc']=='d0b8ddb6' and phrase['missed']=='0','Phrase mismatch')
            else:
                for rep in (1,2):
                    for load in (0,1):
                        live()
                        for kind in range(6):
                            run(f'bench138 {kind} {load}',rep,load)
        finally:
            gate()
            require(ask(p,'off')=='OK off','Close SD')
            identity(p,app)
if __name__=='__main__':
    collect(Path(sys.argv[1]),sys.argv[2])
