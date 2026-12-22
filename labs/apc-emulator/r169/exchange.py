"""Open the other Linux CPU's saved project, edit, return it and verify recall."""
from pathlib import Path
import sys
from crossing import Engine

mode, path, *argv = sys.argv[1:]
engine = Engine(argv)
data = Path(path).read_bytes()
assert engine.call(f'load {len(data)}', data) == 'ok'
state = engine.call('status')
assert 'enabled=0' in state and 'running=0' in state and 'take=2 previous=1' in state
assert 'rows=9' in state
if mode == 'change':
    assert engine.call('program 1 6') == 'ok'
    returned = engine.binary('save')
    assert returned == Path('Return.mmp').read_bytes()
    Path('LinuxReturn.mmp').write_bytes(returned)
elif mode == 'verify':
    assert 'generation=4' in state
    assert engine.call('enable') == engine.call('loop') == 'ok'
    assert any(engine.block(1024)[2])
else:
    raise ValueError(mode)
print(mode, path, state)
engine.close()
