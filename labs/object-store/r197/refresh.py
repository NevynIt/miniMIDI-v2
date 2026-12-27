from pathlib import Path
from build import integrate
import sys
dest=Path('../web/build/index.html')
tmp=dest.with_suffix('.r197')
tmp.write_text(integrate(Path(sys.argv[1]).read_text()))
tmp.replace(dest)
