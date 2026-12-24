"""Bounded host print admission while the full Android rack is sounding."""
import sys
from crossing import Engine

e = Engine(sys.argv[1:])
assert e.call('enable') == e.call('op 12 1 60 100') == 'ok'
assert e.call('op 7 61 0 0').startswith('error')
assert any(e.block()[2])
assert e.call('op 12 1 60 0') == e.call('op 10 1 -2 0') == 'ok'
assert e.call('op 7 10 0 0') == 'ok'
assert 'pending=1' in e.call('status')
assert e.call('save').startswith('error')
assert e.call('panic') == 'ok' and not any(e.block()[2])
e.close()
print('61-second print refused, note intact, unload, ten-second retry, unfinished save refused, Panic silent')
