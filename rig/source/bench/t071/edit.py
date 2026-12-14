import os,re,hashlib
from pathlib import Path
src=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing/t038-collector-v3.c"
b=src.read_bytes()
assert hashlib.sha256(b).hexdigest()=="68b4666c012647fb50a43b631c8d8fad925c1ed260cf17aefbc709ae80d99b3c"
s=b.decode()
s=s.replace('#include "t038-frozen.h"','#include "t071-frozen.h"')
s='/* T071 T069 derivative of exact T038 v3. Offline preparation; native CLI held. */\n'+s
s=s.replace('MAX_FENCE_READ=20,NTAGS=48','MAX_FENCE_READ=20,NTAGS=42')
s=s.replace('bool synthetic, baseline, alt0, safe_restore, pending;', 'bool synthetic, baseline, alt0, pending, gated;')
s=s.replace('unsigned tags[NTAGS], ntag, set1_requests, groups;', 'unsigned tags[NTAGS], ntag, set1_requests, groups, grant_k, g_tags[2], grant_attempts;')
s=s.replace('\"kind\":\"control\",\"via\":\"control-in\"','\"kind\":\"control\",\"handleId\":1,\"via\":\"control-in\"')
a=s.index('/* This is the only call site')
z=s.index('static unsigned left_ms',a)
s=s[:a]+s[a:z].replace('/* This is the only call site for the alt API. Cannot be used with an unreaped request. */','/* Dedicated sole stop. SET1 is reached only from the grant pair. */').replace('(alt<=1)&&usable(r)&&positive_gate&&(alt==0||r->alt0)','alt==0&&usable(r)&&positive_gate').replace('    if (alt==1) r->set1_requests++;\n','').replace('r->alt0=false; r->safe_restore=false;','r->alt0=false;').replace('\"kind\":\"control\",\"via\":','\"kind\":\"control\",\"handleId\":1,\"via\":')+s[z:]
a=s.index('static bool restated_stop')
z=s.index('static bool capture_burst',a)
s=s[:a]+s[z:]
a=s.index('static bool run_sequence')
z=s.index('/* Native backend.',a)
seq=Path('sequence.cfrag').read_text().replace('fence_order(&j3)&&(W(&j3,fenceOwnedMask)||W(&j3,fenceBufStatus)||W(&j3,fenceOldRefs))&&',
  'fence_order(&j3)&&W(&j3,fenceOwnedMask)==1&&owned_bank(&j3,1,64)&&\n                  W(&j3,live_ticket)==W(&j3,stopEntry_ticket)&&')
s=s[:a]+seq+'\n'+s[z:]
s=s.replace('bool claimed[2], detach_permitted, did_detach, retained_inflight;', 'bool claimed[2], retained_inflight;')
s=s.replace('desc.bcdDevice!=0x0301','desc.bcdDevice!=0x0302')
a=s.index('static bool check_projection')
s=s[:a]+'''static bool exact_raw_desc(const char *dir,const uint8_t *d,size_t dn,const uint8_t *c,size_t cn) {
    uint8_t b[256];
    char path[128];
    if (dn+cn>sizeof(b)||snprintf(path,sizeof(path),"%s/descriptors",dir)>=(int)sizeof(path)) return false;
    FILE *f=fopen(path,"rb");
    if (!f) return false;
    size_t n=fread(b,1,sizeof(b),f);
    bool ok=!ferror(f);
    if (fclose(f)) return false;
    return ok&&n==dn+cn&&!memcmp(b,d,dn)&&(!cn||!memcmp(b+dn,c,cn));
}
'''+s[a:]
s=s.replace('!val_eq(YD,"serial",p1_strings[3])', '!val_eq(YD,"bcdDevice","0302")||!val_eq(YD,"speed","12")||!val_eq(YD,"serial",p1_strings[3])')
s=s.replace('!val_eq(ZERO,"product","Debugprobe on Pico (CMSIS-DAP)"))', '''!val_eq(ZERO,"product","Debugprobe on Pico (CMSIS-DAP)")||y!=42||
        !exact_raw_desc(YD,p1_dev,sizeof(p1_dev),p1_cfg,sizeof(p1_cfg))||
        !exact_raw_desc(ZERO,zero_desc,sizeof(zero_desc),NULL,0))''')
a=s.index('static bool native_identity_and_claim')
s=s[:a]+Path('native.cfrag').read_text()+s[a:]
s=s.replace('    int rc=libusb_init(&n->ctx);','''    bool free_ac=iface_driver(n,AC,"pre-open-AC",false);
    bool free_as=iface_driver(n,AS,"pre-open-AS",false);
    if (!gate(r,free_ac&&free_as,"default-stop-either-bound-or-driver-unknown")) return false;
    int rc=libusb_init(&n->ctx);''')
a=s.index('    if (!gate(r,(!n->initial_driver')
z=s.index('/* Self-test backend:',a)
s=s[:a]+'''    if (!gate(r,!n->initial_driver[AC]&&!n->initial_driver[AS],
              "no-kernel-owner-either-interface")) return false;
    for (int i=0;i<2;i++) {
        if (!gate(r,usable(r)&&iface_driver(n,i,"immediate-pre-claim",false),
                  "stable-same-handle-before-unbound-claim")) return false;
        rc=libusb_kernel_driver_active(n->h,i);
        owner("kernel-driver-before-claim",i,rc);
        if (!gate(r,rc==0,"driver-state-unbound-immediately-before-claim")) return false;
        rc=libusb_claim_interface(n->h,i);
        owner("exclusive-claim",i,rc);
        if (!gate(r,rc==0,"actual-exclusive-interface-claim")) return false;
        n->claimed[i]=true;
    }
    bool claimed_ac=iface_driver(n,AC,"after-both-claims-AC",true);
    bool claimed_as=iface_driver(n,AS,"after-both-claims-AS",true);
    return gate(r,claimed_ac&&claimed_as&&usable(r),"same-parent-with-exclusive-AC0-AS1");
}

static void native_finish(struct native *n,struct run *r) {
    if (!n->h) {
        if (n->ctx) libusb_exit(n->ctx);
        return;
    }
    /* Explicit release, auto-detach, and restore are absent from this build.
     * With claims/unreaped state, process exit can release usbfs custody;
     * this is neither a deliberate SET0 nor proof of clean/reaped state. */
    if (n->retained_inflight||r->pending||n->claimed[0]||n->claimed[1]) {
        uint64_t t=us();
        (void)lifetime("held-until-process-exit-no-explicit-release-or-control",t,t,false,-1);
        owner("cleanup-held-no-manual-release-alt-restore-close-or-transfer-free_OS-exit-not-reap-proof",-1,-1);
        return;
    }
    uint64_t t=us();
    libusb_close(n->h);
    (void)lifetime("libusb_close_void_return",t,us(),true,0);
    libusb_exit(n->ctx);
}

'''+s[z:]
s=s.replace('    n.detach_permitted=argc==7;\n','')
s=s.replace('native_finish(&n,&r,seq);','native_finish(&n,&r);')
s=s.replace('if ((argc!=6&&argc!=7)||', 'if (argc!=6||').replace('||\n        (argc==7&&strcmp(argv[6],"--allow-explicit-detach-and-safe-restore"))','')
s=s.replace(' [--allow-explicit-detach-and-safe-restore]','')
s=s.replace('    if (signal(SIGINT,request_stop)', '''    /* This exact offline build must never enumerate or open the live YD. A
     * later separately reviewed release needs exact Builder/boot provenance. */
    static const bool native_enabled=false;
    if (!native_enabled) { fputs("T071 offline-only: native CLI disabled\\n",stderr); return 2; }
    if (signal(SIGINT,request_stop)''')
Path('t071-collector.c').write_text(s)
