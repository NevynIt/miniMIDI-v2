from pathlib import Path
p=Path('t071-collector.c'); s=p.read_text()
a=s.index('/* Self-test backend:')
z=s.index('static void fake_snap',a)
s=s[:a]+Path('model.cfrag').read_text()+s[z:]
s=s.replace('||stopped_e==2','').replace('    if (!f->alt&&e==1&&f->mode==SIM_DIRTY_CONFIRM&&++f->j3reads>1) w[F_fenceOldRefs]=1;\n','')
a=s.index('    if (f->alt&&e==2&&')
z=s.index('static void fake_burst',a)
s=s[:a]+'''    if (e==1&&!captured&&f->mode==SIM_J1_NO_OWNER)
        for (unsigned i=F_live_ticket;i<=F_live_bufStatus;i++) w[i]=0;
}
'''+Path('model-control.cfrag').read_text()+s[z:]
a=s.index('static int self_test('); z=s.index('static bool make_tags',a)
s=s[:a]+Path('suite.cfrag').read_text()+s[z:]
s=s.replace('static bool make_tags(unsigned tags[NTAGS]) {\n    for(unsigned i=0;i<NTAGS;)', 
            'static bool make_tags(unsigned tags[NTAGS+3]) {\n    for(unsigned i=0;i<NTAGS+3;)')
s=s.replace('return self_test();','return self_test(false);\n    if (argc==2&&!strcmp(argv[1],"--example-model")) return self_test(true);')
s=s.replace('NDUMMY','')
s=s.replace('    if (!make_tags(r.tags)||', '    unsigned tags[NTAGS+3];\n    if (!make_tags(tags)||')
s=s.replace('    plan_line(&r,&n,argv,lv);','    r.grant_k=tags[0]; r.g_tags[0]=tags[1]; r.g_tags[1]=tags[2];\n    memcpy(r.tags,tags+3,sizeof(r.tags));\n    plan_line(&r,&n,argv,lv);')
s=s.replace('T038 STOP','T071 STOP').replace('usage: t038-collector','usage: t071-collector')
s=s.replace('\"SET1requests\":%u,\"groups\":%u', '\"gated\":%s,\"grantAttempts\":%u,\"SET1requests\":%u,\"groups\":%u')
s=s.replace('jbool(r->s),r->set1_requests,r->groups','jbool(r->s),jbool(r->gated),r->grant_attempts,r->set1_requests,r->groups')
a=s.index('static void plan_line(struct run *r'); z=s.index('int main(',a)
s=s[:a]+'''static void plan_line(struct run *r,const struct native *n,char **argv,const struct libusb_version *lv) {
    printf("{\\"kind\\":\\"plan\\",\\"collectorVersion\\":\\"T071-v1\\",\\"us\\":%"PRIu64",\\"syntheticOnly\\":%s,"
           "\\"releaseSHA256\\":\\"%s\\",\\"oracleSHA256\\":\\"%s\\",\\"grantReleaseSHA256\\":\\"%s\\",\\"grantOracleSHA256\\":\\"%s\\","
           "\\"descriptorSHA256\\":\\"%s\\",\\"zeroDescriptorSHA256\\":\\"%s\\","
           "\\"build\\":\\"%s\\",\\"uf2SHA256\\":\\"%s\\",\\"buildManifestSHA256\\":\\"%s\\","
           "\\"path\\":\\"3-1\\",\\"bus\\":3,\\"address\\":%u,\\"vid\\":\\"cafe\\",\\"pid\\":\\"4009\\","
           "\\"bcdDevice\\":\\"0302\\",\\"product\\":\\"%s\\",\\"serial\\":\\"%s\\",\\"speed\\":\\"FS\\","
           "\\"config\\":1,\\"AC\\":0,\\"AS\\":1,\\"endpoint\\":129,\\"freq\\":48000,\\"channels\\":1,\\"format\\":\\"S16_LE\\","
           "\\"slots\\":%d,\\"slotBytes\\":%d,\\"controlTimeoutMs\\":%d,\\"burstTimeoutMs\\":%d,"
           "\\"cancelReapTimeoutMs\\":%d,\\"fenceWindowUs\\":%d,\\"maxFenceReads\\":%d,"
           "\\"grantK\\":%u,\\"guardTags\\":[%u,%u],\\"grantTimeoutMs\\":250,"
           "\\"allowExplicitDetachAndSafeRestore\\":false,\\"maxStarts\\":1,"
           "\\"libusb\\":\\"%u.%u.%u.%u\\",\\"deviceHex\\":\\"",
           us(),jbool(r->synthetic),P1_RELEASE_SHA,P1_ORACLE_SHA,G_RELEASE_SHA,G_ORACLE_SHA,G_DESC_SHA,G_ZERO_DESC_SHA,
           argv[3],argv[4],argv[5],n->address,p1_strings[2],p1_strings[3],
           SLOTS,PKT,CTRL_MS,BURST_MS,REAP_MS,FENCE_US,MAX_FENCE_READ,r->grant_k,r->g_tags[0],r->g_tags[1],
           lv->major,lv->minor,lv->micro,lv->nano);
    hex(p1_dev,sizeof(p1_dev));
    printf("\\",\\"configHex\\":\\"");hex(p1_cfg,sizeof(p1_cfg));
    printf("\\",\\"tags\\":[");
    for (unsigned i=0;i<NTAGS;i++) printf("%s%u",i?",":"",r->tags[i]);
    puts("],\\"expectedBurstSHA256\\":[\\""G_BURST_SHA"\\"]}");
    (void)emitted();
}
'''+s[z:]
p.write_text(s)
