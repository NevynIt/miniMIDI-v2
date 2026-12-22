// Silent 120 BPM event sink on Alpha. No renderer or host timing dependency.
constexpr unsigned bars=8, frames=96000;
struct Row {
    const char* status="BASE";
    Packet layer{};
    unsigned local=0, haloOn=0, off=0, lag=0, peak=0, elapsed=0;
};
static Row rows[bars];
static Client band;
static bool running,issued;
static u32 origin,indexBar,step;
static Note chord[]={{62,72,0,0},{65,68,0,0},{69,70,0,0},{72,110,0,0}};
static void ask(){
    if(band.request(origin,7,indexBar+2,(indexBar+1)*frames,chord,indexBar%2?4:3))
        bus.start(band.query);
}
extern "C" void service_tick(){
    if(!running) return;
    u32 t=time_us_32();
    u32 now=(t-origin)*48/1000;
    Row& row=rows[indexBar];
    u32 phase=now-indexBar*frames;
    // Process note-offs before attacks. No pitch is sustained across a bar.
    while(step<=16 && phase>=step*6000){
        u32 lag=phase-step*6000;
        if(lag>row.lag) row.lag=lag;
        if(step%4==2) row.off++;
        if(step<16 && step%4==0) row.local++;
        for(unsigned j=0;j<row.layer.count;j++){
            auto v=row.layer.notes[j];
            if(step==v.step+v.length) row.off++;
            if(step==v.step) row.haloOn++;
        }
        ++step;
    }
    if(phase>=frames){
        step=0;issued=false;
        if(++indexBar==bars) running=false;
        return;
    }
    if(indexBar+1==bars || phase<frames/2) return;
    Row& next=rows[indexBar+1];
    if(!issued){
        issued=true;
        if(!band.boot) bus.start(band.hello(origin));
        else ask();
    }
    if(!bus.busy()) return;
    u32 start=time_us_32();
    auto status=bus.poll();
    u32 cost=time_us_32()-start;
    if(cost>next.peak) next.peak=cost;
    if(bus.busy()) return;
    next.elapsed+=time_us_32()-bus.started;
    if(status!=Bus::Done){
        next.status=status==Bus::Timeout?"TIMEOUT":"NACK";
        band.cancel();
    }else if(band.query.kind==Hello){
        if(band.bind(bus.rx)) ask();
        else next.status="UNBOUND";
    }else{
        now=(time_us_32()-origin)*48/1000;
        auto result=band.receive(bus.rx,now);
        if(band.take(next.layer,now)) next.status="PLAY";
        else next.status=result==Stale?"STALE":"DROP";
    }
}
static bool rehearsal(char* s,char* out,unsigned n){
    if(!strcmp(s,"run") && !running && client.boot){
        for(auto& row:rows) row=Row{};
        band=client;
        origin=time_us_32();
        indexBar=step=0; issued=false; running=true;
        snprintf(out,n,"RUN\n");
    }else if(!strncmp(s,"row",3) && strlen(s)==4 && s[3]>='1' && s[3]<='8' && !running){
        auto& r=rows[s[3]-'1'];
        auto& tag=r.layer.tag;
        snprintf(out,n,"%s boot=%08x bar=%u id=%u us=%u max=%u local=%u count=%u off=%u lag=%u\n",
            r.status,unsigned(tag.boot),unsigned(tag.bar),unsigned(tag.id),r.elapsed,r.peak,r.local,r.haloOn,r.off,r.lag);
    }else if(running && (!strcmp(s,"stop")||!strcmp(s,"scene")||!strcmp(s,"panic"))){
        running=false; band.cancel();
        if(bus.busy()) bus.fail(Bus::Timeout);
        snprintf(out,n,"CANCEL\n");
    }else if(running && strcmp(s,"id") && strcmp(s,"bootsel") && strcmp(s,"reboot"))
        snprintf(out,n,"BUSY\n");
    else return false;
    return true;
}
