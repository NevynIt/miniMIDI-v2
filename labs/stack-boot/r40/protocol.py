"""Common R40 target tuple and byte-exact page fixture, no device access."""
import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
INDEX = json.loads((HERE/'results/index.json').read_text())
IMAGE = (HERE/'results/voice2.bin').read_bytes()
DIGEST = '483193d67c806e0e281377d9d5ca9012a8fdded3794db3ddb6ca2a0089cf42da'
OFFER = 'BEGIN RP2040 B 50447350C057631C 684018 ABI1 2 4096 ' + DIGEST
PAGES = [IMAGE[i:i+256] for i in range(0,4096,256)]

def check_image():
    slot = INDEX['slots'][1]
    if (len(IMAGE) != 4096 or hashlib.sha256(IMAGE).hexdigest() != DIGEST
        or slot['sha256'] != DIGEST or slot['entry'] != 0x10009001
        or [hashlib.sha256(page).hexdigest() for page in PAGES] != slot['pages']):
        raise ValueError('candidate changed')

check_image()
