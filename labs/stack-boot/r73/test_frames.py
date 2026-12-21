import binascii
from experiment import receipt
for seq in (1,256,378,65535):
    msg=seq.to_bytes(2,'big')+b'ORIGINAL'.ljust(56,b'\0')
    wire=msg+binascii.crc_hqx(msg,65535).to_bytes(2,'big')
    assert receipt(wire,seq,False)==(0,'ORIGINAL')
    for n in range(1,9):
        buf=bytes(n)+wire
        assert receipt(buf,seq,True)==(n,'ORIGINAL')
        assert receipt(buf,seq,False) is None
        assert receipt(buf[:-1],seq,True) is None
    assert receipt(bytes(9)+wire,seq,True) is None
    assert receipt(b'X'+wire,seq,True) is None
    assert receipt(wire,seq-1,True) is None
    for i in range(len(wire)):
        corrupt=bytearray(wire)
        corrupt[i]^=1
        assert receipt(corrupt,seq,True) is None
