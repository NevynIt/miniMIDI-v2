#!/usr/bin/env python3
"""Bind the accepted T071 delta to T075 and an externally verified fresh boot."""
import hashlib
from pathlib import Path
import sys
a=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(a).hexdigest()=="df3949ed6c0a83c56fd50e8653c316f26f269dcb4f842bfdc662a3a6831da40f"
s=a.decode()
s='/* T075 exact candidate binding of T071; stage only, never live without separate release. */\n'+s
s=s.replace('static const char *const passive_names[]=', '''#define EXACT_BUILD "T075-022524f2ba6c"
#define EXACT_UF2 "85d1f2a994702d7236d372734176017aec6e10e3f0c3e5b84b9e90452ab73a63"
#define EXACT_MANIFEST "d55af386e2a8b6a734535b573ca44fa60320c10d154f9988ea6abbbc4e11df91"
static const char *const passive_names[]=''')
s=s.replace('    unsigned address;','    unsigned address;\n    uintmax_t want_sd,want_si,want_nd,want_ni;',1)
s=s.replace('    struct stat d,z,f;','    struct stat d,z,f,zn;',1)
old='''    if (snprintf(want,sizeof(want),"%u:%u",major(f.st_rdev),minor(f.st_rdev))>=(int)sizeof(want)||
        !val_eq(YD,"dev",want)) return false;'''
new='''    if (snprintf(want,sizeof(want),"%u:%u",major(f.st_rdev),minor(f.st_rdev))>=(int)sizeof(want)||
        !val_eq(YD,"dev",want)||(uintmax_t)d.st_dev!=n->want_sd||(uintmax_t)d.st_ino!=n->want_si||
        (uintmax_t)f.st_dev!=n->want_nd||(uintmax_t)f.st_ino!=n->want_ni||
        major(f.st_rdev)!=189||minor(f.st_rdev)!=255+n->address||
        z.st_dev!=158||z.st_ino!=458308||lstat("/dev/bus/usb/003/042",&zn)||!S_ISCHR(zn.st_mode)||
        zn.st_dev!=7||zn.st_ino!=2425||major(zn.st_rdev)!=189||minor(zn.st_rdev)!=297||
        !val_eq(ZERO,"dev","189:297")) return false;'''
assert old in s
s=s.replace(old,new)
old='''        rc=libusb_claim_interface(n->h,i);
        owner("exclusive-claim",i,rc);
        if (!gate(r,rc==0,"actual-exclusive-interface-claim")) return false;
        n->claimed[i]=true;'''
new='''        rc=libusb_claim_interface(n->h,i);
        if (!rc) n->claimed[i]=true; /* capture actual state even if log/flush fails */
        owner("exclusive-claim",i,rc);
        if (!gate(r,rc==0,"actual-exclusive-interface-claim")) return false;'''
assert old in s
s=s.replace(old,new)
# The frozen control sequence, fake model, v3 ISO code and safe finish are not modified.
start=s.index('static bool simple_label('); end=s.index('static bool digest(',start)
s=s[:start]+'''static bool node_id_arg(const char *x,uintmax_t *v) {
    if (!*x||strspn(x,"0123456789")!=strlen(x)) return false;
    char *end=NULL;
    errno=0;
    *v=strtoumax(x,&end,10);
    return !errno&&end&&!*end&&*v;
}
'''+s[end:]
s=s.replace(r'\"collectorVersion\":\"T071-v1\"',r'\"collectorVersion\":\"T071-T075-v2\"')
# Add external boot commitment without looking beyond the model argv.
s=s.replace(r'    printf("\",\"tags\":[");',
            r'''    printf("\",\"bootReceiptSHA256\":");
    if (r->synthetic) fputs("null",stdout); else printf("\"%s\"",argv[6]);
    printf(",\"tags\":[");''')
start=s.index('    if (argc!=6||'); end=s.index('    if (signal(SIGINT',start)
s=s[:start]+'''    if (argc!=11||strcmp(argv[1],"--candidate-once-after-reviewed-boot")||
        !numeric(argv[2],127,&n.address)||n.address==70||
        strcmp(argv[3],EXACT_BUILD)||strcmp(argv[4],EXACT_UF2)||strcmp(argv[5],EXACT_MANIFEST)||
        !digest(argv[6])||!node_id_arg(argv[7],&n.want_sd)||!node_id_arg(argv[8],&n.want_si)||
        !node_id_arg(argv[9],&n.want_nd)||!node_id_arg(argv[10],&n.want_ni)||
        n.want_si==1442717||n.want_ni==2980) {
        fputs("T075 STOP: exact separately reviewed fresh boot binding required\\n",stderr);
        return 2;
    }
'''+s[end:]
s=s.replace('v->micro==26)?0:1','v->micro==26&&v->nano==11724)?0:1')
s=s.replace('lv->micro!=26)', 'lv->micro!=26||lv->nano!=11724)')
s=s.replace('char name[64], dir[4096], root[64], f[4096], drv[4096];',
            'char name[64], dir[4096], root[128], f[4096], drv[4096];')
Path(sys.argv[2]).write_text(s)
