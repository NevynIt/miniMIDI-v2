    if(!strcmp(s,"lamps")){
      if(!io.apcPad())return "APC cable 1 unavailable or busy";
      rig.testUntil=p.frame()+96000;
      rig.painted[0]=false;rig.cursor[0]=0;
      return "green pads 0 and 7 queued for two seconds";
    }
    if(!strcmp(s,"home") && rig.roles[2].generation){
      p.a.panel.setPage(live::Home);
      rig.painted[0]=false;rig.cursor[0]=0;return ok;
    }
    if(!strcmp(s,"panel") || !strcmp(s,"repaint")){
      if(*s=='r'){rig.painted[0]=false;rig.cursor[0]=0;}
      snprintf(reply,sizeof reply,"APC keys=%d panel=%d cable=1 page=%s slot=%u rx=%u lit=%u queued=%u busy=%u usbBytes=%u raw1=%u knob=K%u value=%u master=%u %.55s",
        !!rig.roles[1].generation,!!rig.roles[2].generation,live::pages[p.a.panel.page],
        p.selection(0),rig.panelRx,rig.lit,rig.lampTx,rig.blocked,io.apcBytes,io.rawPanel,io.knob,io.delta,p.set.song.master,p.a.panel.msg);
      return reply;
    }
    if(!strcmp(s,"patch") || sscanf(s,"patch %u %u",&a,&b)==1){
      if(!strcmp(s,"patch"))a=p.selection(0);
      if(a<1 || a>16)return "slot 1..16";
      auto q=p.rack.applied(a);
      if(!q)return "slot inactive";
      const char *name="Custom";
      for(unsigned i=0;i<unsigned(mm159::Sound::Count);++i){
        auto v=mm159::Sound(i);
        auto stock=mm159::stock(v);
        if(!memcmp(&q->voice,&stock->voice,sizeof q->voice) &&
           !memcmp(q->insert,stock->insert,sizeof q->insert))name=mm159::name(v);
      }
      auto fx=[](unsigned k){return k==0?"off":k==2?"drive":k==8?"pole":k==255?"VM":k==253?"filter":"custom";};
      char sample[32];
      int gm=mm159::programGM(*q),pk=mm159::pocket(*q);
      if(gm>=0 || pk>=0){
        snprintf(sample,sizeof sample,"%s %d",gm>=0?"GM":"Pocket",1+(gm>=0?gm:pk));
        name=sample;
      }
      snprintf(reply,sizeof reply,"slot=%u %s voiceID=%u volume=%u pan=%u colour=%u inserts=%s(%u),%s(%u) Cascade return send=%u voices=%u",
        a,name,q->voice.kind,p.settings.slot[a-1].volume,q->pan,q->colour,
        fx(q->insert[0].kind),q->amount[0],fx(q->insert[1].kind),q->amount[1],p.settings.send,p.rack.demand().voices);
      return reply;
    }
