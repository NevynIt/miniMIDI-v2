from pathlib import Path
p=Path('../web/index.html')
s=p.read_text()
a,b='<!-- FW-Q06 -->','<!-- FW-G03 -->'
assert s.count(b)==1
p.write_text(s.split(a if a in s else b)[0]+a+'\n'+Path('panel.html').read_text().replace('TRACE235',Path('golden.txt').read_text().splitlines()[-1])+b+s.split(b)[1])
