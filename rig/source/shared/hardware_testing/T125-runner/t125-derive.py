#!/usr/bin/env python3
"""File-only reproduction from exact T075 source. Preserve all measurement sections."""
import hashlib
from pathlib import Path
import sys
def sha(x):return hashlib.sha256(x).hexdigest()
def replace(s,a,b):
    if s.count(a)!=1: raise ValueError(f"source predicate not unique: {a}")
    return s.replace(a,b)
base,out=map(Path,sys.argv[1:])
src=base.read_bytes()
if sha(src)!="e55730a2658ab8da0348b9bb61fd7af22277a11d512dcb14b3e88f641026bf9b":
    raise ValueError("not exact T075 source")
s=src.decode("ascii")
s="/* T125 named custody only; P/G/ISO/p64 are unchanged T075. */\n"+s
s=replace(s,"#include <errno.h>", "#include <errno.h>\n#include <fcntl.h>\n#include <linux/usbdevice_fs.h>\n#include <sys/ioctl.h>")
s=replace(s,"    int initial_driver[2];","    int fd;\n    bool raw_attempted[2],raw_success[2],both;")
s=replace(s,"    return n->h&&check_projection(n,false);",
"""    struct stat s;
    return n->h&&n->fd>=0&&!fstat(n->fd,&s)&&S_ISCHR(s.st_mode)&&stat_id(&s,&n->devnode)&&check_projection(n,false);""")
# Reuse passive projection with only this mode's allowed input driver branch.
s=replace(s,"/* A no-driver observation is deliberately required before opening/claiming.\n * A kernel-driver query alone would hide an existing usbfs claimant. */",
            "/* Named successor: unbound or exact snd-usb-audio only before mutating; usbfs after. */")
s=replace(s,'(want_claimed ? (bound&&owner_name&&!strcmp(owner_name,"usbfs")) : !bound);',
            '(want_claimed ? (bound&&owner_name&&!strcmp(owner_name,"usbfs")) :\n'
            '                           (!bound||(owner_name&&!strcmp(owner_name,"snd-usb-audio"))));')
x=s.index("static bool native_identity_and_claim")
pre=s[x:s.index("    bool free_ac=",x)]
y=s.index("    static const uint8_t dev[]={",x)
z=s.index("    for (int i=0;i<2;i++) {\n        n->initial_driver",y)
descriptors=s[y:z]
k=s.index("/* Fake host and exact raw reply emitter.",z)
s=s[:x]+"static bool same_handle_descriptors(struct run *r) {\n"+descriptors+     '    return true;\n}\n\n#include "t125-named.inc"\n\n'+pre+ \
    "    struct named_entry e={n,r};\n    return named_path(&e,named_step);\n}\n\n"+s[k:]
s=replace(s,'T071-T075-v2','T125-named-v1')
s=replace(s,'           "\\"allowExplicitDetachAndSafeRestore\\":false,\\"maxStarts\\":1,"',
            '           "\\"allowExplicitDetachAndSafeRestore\\":false,\\"namedDetachPossible\\":%s,"\n'
            '           "\\"custodyMode\\":\\"%s\\",\\"maxStarts\\":1,"')
s=replace(s,'           lv->major,lv->minor,lv->micro,lv->nano);\n    hex(p1_dev',
            '           jbool(!r->synthetic),r->synthetic?"model-measurement-only":"named-AC0-AS1-same-fd",\n'
            '           lv->major,lv->minor,lv->micro,lv->nano);\n    hex(p1_dev')
s=replace(s,'    if (argc==2&&!strcmp(argv[1],"--self-test")) return self_test(false);',
            '    if (argc==2&&!strcmp(argv[1],"--self-test")) return self_test(false);\n'
            '    if (argc==2&&!strcmp(argv[1],"--named-custody-self-test")) return named_self_test();')
s=replace(s,'    struct native n={0};','    struct native n={.fd=-1};')
s=replace(s,'"--candidate-once-after-reviewed-boot"','"--named-once-after-reviewed-boot"')
s=replace(s,'n.address==70||','n.address==70||n.address==76||')
s=replace(s,'n.want_si==1442717||n.want_ni==2980)','(n.want_si==1442717||n.want_si==1651734)||(n.want_ni==2980||n.want_ni==3055))')
s=replace(s,'T075 STOP: exact separately reviewed fresh boot binding required',
            'T125 STOP: exact separately reviewed fresh boot binding required for named mode')
# Static byte-for-byte fence; no production changes to controls or fixture.
for a,b in (("static uint32_t le32","/* Native backend."),("static int native_ctrl","static void owner("),
            ("/* Fake host and exact raw reply emitter.","static bool make_tags")):
    f=lambda t:t[t.index(a):t.index(b,t.index(a))]
    if f(s)!=f(src.decode("ascii")): raise ValueError("measurement span unexpectedly changed")
out.write_bytes(s.encode("ascii"))
