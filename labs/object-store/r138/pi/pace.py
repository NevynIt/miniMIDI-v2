"""Private operator test on the approved Files138 session. No PCM exported."""
from port import live, params, board, ask, identity, require, gate
import json,sys
from pathlib import Path
if __name__=='__main__':
    live()
    before=json.loads((Path(sys.argv[1])/'identity.json').read_text())
    with board.console() as p:
        identity(p,'Files138')
        try:
            state=params(ask(p,'start138'))
            require(state.get('ok')=='1' and all(state[k]==before[k] for k in ('cid','capacity','spi','cpu')),'Unexpected card')
            pages=[int(v) for v in sys.argv[2:]] or [2,8]
            require(len(pages)<=2 and all(2<=n<=8 for n in pages),'Use one or two explicit buffer sizes')
            for command in ['wav138','bench138 7 0','phrase138']+['pace138 '+str(n) for n in pages]:
                line=ask(p,command,20)
                print(line)
                data=params(line)
                require(data.get('ok')=='1','Operation failed')
                if command.startswith('pace'):
                    require(data['frames']=='262144' and data['blocks']=='5462' and int(data['refills'])<=768,'Incomplete timeline')
                    if data['underruns']=='0':
                        require(data['refills']=='768' and data['crc']=='5979a188','Stream CRC mismatch')
                if command=='phrase138':
                    require(data['crc']=='d0b8ddb6','Phrase mismatch')
        finally:
            gate()
            require(ask(p,'off')=='OK off','Close SD')
            identity(p,'Files138')
