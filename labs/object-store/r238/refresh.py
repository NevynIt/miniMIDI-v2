from embed import Path, integrate
import sys
dest=Path('../web/build/index.html')
tmp=dest.with_suffix('.r238')
tmp.write_text(integrate(Path(sys.argv[1]).read_text()))
tmp.replace(dest)
