import errno,gzip,hashlib,io,json,lzma,os,re,stat,struct,sys
def log(k,**x): print(json.dumps(dict(kind=k,**x),sort_keys=True),flush=True)
def meta(p,follow=False):
    try:
        s=os.stat(p,follow_symlinks=follow)
        log("metadata",path=p,follow=follow,mode=stat.filemode(s.st_mode),dev=s.st_dev,ino=s.st_ino,size=s.st_size)
        return s
    except OSError as e:
        log("unavailable",path=p,op="stat" if follow else "lstat",errno=e.errno,error=str(e))
        return None
def small(p,limit=4096):
    try:
        fd=os.open(p,os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK|os.O_CLOEXEC)
        with os.fdopen(fd,"rb") as f:
            if not stat.S_ISREG(os.fstat(f.fileno()).st_mode): raise ValueError("not a regular metadata file")
            b=f.read(limit+1)
        if len(b)>limit: raise ValueError("read cap exceeded")
        return b
    except (OSError,ValueError) as e:
        log("unavailable",path=p,op="read",errno=getattr(e,"errno",None),error=str(e),limit=limit)
        return None
def text(p):
    b=small(p)
    if b is not None:
        log("live-text",path=p,bytes=len(b),rawHex=b.hex(),text=b.decode("ascii","backslashreplace").strip())
        return b.decode("ascii","backslashreplace").strip()
def notes(b,end):
    at=0; ids=[]
    while at<len(b):
        if len(b)-at<12:
            if any(b[at:]): raise ValueError("short ELF note header")
            break
        begin=at
        namesz,descsz,kind=struct.unpack_from(end+"III",b,at); at+=12
        name=b[at:at+namesz]; at+=(namesz+3)&~3
        d=b[at:at+descsz]; at+=(descsz+3)&~3
        if at>len(b): raise ValueError("short ELF note data")
        if kind==3 and name==b"GNU\0" and 4<=len(d)<=64: ids.append((d.hex(),b[begin:at].hex()))
    return ids
def live_notes(p):
    b=small(p,65536)
    if b is None: return None
    try:
        ids=notes(b,"<" if sys.byteorder=="little" else ">")
        log("live-notes",path=p,bytes=len(b),sha256=hashlib.sha256(b).hexdigest(),
            buildIDNotes=ids,rawNoteFileHex=b.hex() if len(b)<=256 else None)
        return ids[0][0] if len(ids)==1 else None
    except (ValueError,struct.error) as e:
        log("notes-unproved",path=p,error=str(e),bytes=len(b),sha256=hashlib.sha256(b).hexdigest())
        return None
def elf_identity(b):
    if b[:4]!=b"\x7fELF" or len(b)<64 or b[4] not in (1,2) or b[5] not in (1,2):
        raise ValueError("not a supported ELF")
    end="<" if b[5]==1 else ">"
    if b[4]==2:
        shoff=struct.unpack_from(end+"Q",b,40)[0]
        es,n,shstr=struct.unpack_from(end+"HHH",b,58)
        fmt=end+"IIQQQQIIQQ"
    else:
        shoff=struct.unpack_from(end+"I",b,32)[0]
        es,n,shstr=struct.unpack_from(end+"HHH",b,46)
        fmt=end+"IIIIIIIIII"
    if not (es==struct.calcsize(fmt) and shoff>0 and 0<shstr<n<=4096 and shoff+n*es<=len(b)):
        raise ValueError("invalid bounded ELF section table")
    def hdr(i): return struct.unpack_from(fmt,b,shoff+es*i)
    def span(h):
        if h[4]+h[5]>len(b): raise ValueError("short ELF section")
        return b[h[4]:h[4]+h[5]]
    st=span(hdr(shstr)); ids=[]; attrs={}
    for i in range(1,n):
        h=hdr(i); off=h[0]
        if off>=len(st): raise ValueError("bad ELF section name")
        j=st.find(b"\0",off)
        if j<0: raise ValueError("bad ELF section name terminal")
        nm=st[off:j]
        if nm==b".note.gnu.build-id" and h[1]==7: ids.extend(notes(span(h),end))
        if nm==b".modinfo":
            for entry in span(h).split(b"\0"):
                k,d,v=entry.partition(b"=")
                if d and k in (b"name",b"vermagic",b"srcversion",b"version",b"intree"):
                    attrs.setdefault(k.decode(),[]).append(v.decode("ascii","backslashreplace"))
    return ids,attrs
def installed(p,limit):
    b=small(p,limit)
    if b is None: return None
    if p.endswith(".gz"):
        with gzip.GzipFile(fileobj=io.BytesIO(b)) as f: elf=f.read(limit+1)
    elif p.endswith(".xz"):
        with lzma.LZMAFile(io.BytesIO(b)) as f: elf=f.read(limit+1)
    elif p.endswith(".zst"):
        # No shell command, package install, extraction file or init.
        import ctypes as c
        z=c.CDLL("libzstd.so.1")
        z.ZSTD_decompress.argtypes=[c.c_void_p,c.c_size_t,c.c_void_p,c.c_size_t]
        z.ZSTD_decompress.restype=c.c_size_t
        z.ZSTD_isError.argtypes=[c.c_size_t]; z.ZSTD_isError.restype=c.c_uint
        dest=c.create_string_buffer(limit)
        n=z.ZSTD_decompress(dest,limit,b,len(b))
        if z.ZSTD_isError(n): raise ValueError("zstd decode error or cap exceeded")
        elf=dest.raw[:n]
    else: elf=b
    if len(elf)>limit: raise ValueError("ELF decode cap exceeded")
    ids,attrs=elf_identity(elf)
    return dict(rawSHA256=hashlib.sha256(b).hexdigest(),elfSHA256=hashlib.sha256(elf).hexdigest(),
                bytes=len(b),elfBytes=len(elf),buildIDNotes=ids,modinfo=attrs)
u=os.uname()
log("running-uname",sysname=u.sysname,release=u.release,version=u.version,machine=u.machine)
text("/proc/version")
text("/proc/sys/kernel/osrelease")
kid=live_notes("/sys/kernel/notes")
mod="/sys/module/snd_usb_audio"
m0=meta(mod)
init=text(mod+"/initstate")
src=text(mod+"/srcversion")
ver=text(mod+"/version")
taint=text(mod+"/taint")
bid=live_notes(mod+"/notes/.note.gnu.build-id")
m1=meta(mod) if m0 is not None else None
moduleStable=bool(m0 and m1 and stat.S_ISDIR(m0.st_mode) and
                  (m0.st_dev,m0.st_ino)==(m1.st_dev,m1.st_ino))
releaseOK=bool(re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9.+_-]{0,95}",u.release))
sameID=[]
first=None
if moduleStable and (bid or src) and releaseOK:
    for root in ("/lib/modules/","/usr/lib/modules/"):
        base=root+u.release
        r=meta(base,True)
        if not (r and stat.S_ISDIR(r.st_mode)): continue
        if root=="/usr/lib/modules/" and first is not None and (r.st_dev,r.st_ino)==first: continue
        if root=="/lib/modules/": first=(r.st_dev,r.st_ino)
        for suffix in ("",".xz",".zst",".gz"):
            p=base+"/kernel/sound/usb/snd-usb-audio.ko"+suffix
            f=meta(p)
            if not (f and stat.S_ISREG(f.st_mode) and f.st_size<=8*1024*1024): continue
            try:
                got=installed(p,8*1024*1024)
                if got is None: continue
                g=got["modinfo"]
                bid_match=bool(bid and len(got["buildIDNotes"])==1 and got["buildIDNotes"][0][0]==bid)
                vermagic=g.get("vermagic",[])
                consistent=(g.get("name",["snd_usb_audio"])==["snd_usb_audio"] and len(vermagic)==1 and
                    vermagic[0].split()[0:1]==[u.release] and (not src or g.get("srcversion")==[src]))
                log("installed-identity",path=p,**got,buildIDMatch=bid_match,
                    metadataConsistent=consistent,srcversionMatch=bool(src and g.get("srcversion")==[src]))
                if bid_match and consistent: sameID.append(p)
            except (OSError,ValueError,EOFError,struct.error,lzma.LZMAError) as e:
                log("installed-unproved",path=p,error=str(e))
log("result",runningKernelBuildID=kid,liveModuleBuildID=bid,liveModuleSrcversion=src,
    liveModuleInitstate=init,liveModuleVersion=ver,liveModuleTaint=taint,moduleDirectoryStable=moduleStable,
    matchingInstalledPaths=sameID,kernelOrModuleSourcesEstablished=False,
    disposition="live-instanced ELF identity candidate; review only" if sameID else
        "no attributable live-to-installed module identity; stop")
