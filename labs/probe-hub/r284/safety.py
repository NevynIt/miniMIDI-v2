"""A failed execution or context check must never resume the saved thread."""
def guarded(run, restore, reset):
    try:
        result = run()
        restore()
        return result
    except BaseException:
        reset()
        raise

def validate(pc, ipsr, cfsr, hfsr, out, blob):
    if (pc, ipsr, cfsr, hfsr) != (0x2007f310, 0, 0, 0):
        raise RuntimeError("exception or non-return")
    for start,end in [(776,1856),(3072,3328),(3584,3648)]:
        if out[start:end] != blob[start:end]:
            raise RuntimeError("scratch boundary")

if __name__ == '__main__':
    for fault in ['timeout','pc','exception','guard','restore','ok']:
        log=[]
        def run():
            if fault=='timeout': raise TimeoutError
            out=bytearray(4096)
            out[3584]=int(fault=='guard')
            validate(0x2007f310+(fault=='pc'),0,0x1000000*(fault=='exception'),0,out,bytes(4096))
        def restore():
            if fault=='restore': raise RuntimeError
            log.append('resume')
        try: guarded(run,restore,lambda:log.append('reset'))
        except (RuntimeError,TimeoutError): pass
        assert log==['resume' if fault=='ok' else 'reset']
    print("Return and five failure branches passed")
