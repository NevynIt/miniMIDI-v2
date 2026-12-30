#pragma once
#include "engine.hpp"

// Compact song memories in RAM. Refuse an oversize save before changing the old take.
struct Take {
  struct Note { unsigned short position; Hit hit; };
  Note data[128]; u8 patterns[16];unsigned short bpm,count;
  bool save(const Song& song){
    int n=0;
    for(auto& row:song.track)for(auto& pat:row)for(auto& cell:pat)
      for(auto hit:cell.hits)if(hit.note&&++n>128)return false;
    count=0;bpm=song.bpm;
    for(int s=0;s<16;++s){
      patterns[s]=song.pattern[s];
      for(int p=0;p<5;++p)for(int j=0;j<32;++j)
        for(auto hit:song.track[s][p][j].hits)if(hit.note)
          data[count++]={static_cast<unsigned short>((s*5+p)*32+j),hit};
    }
    return true;
  }
  void recall(Song& song)const{
    __builtin_memset(&song,0,sizeof song);
    song.bpm=bpm;
    for(int s=0;s<16;++s)song.pattern[s]=patterns[s];
    for(int i=0;i<count;++i){
      int j=data[i].position;
      for(auto& hit:song.track[j/160][(j/32)%5][j%32].hits)if(!hit.note){hit=data[i].hit;break;}
    }
  }
};
struct Instrument {
  Rack rack,memory[8];
  Song song;Take takes[8];
  Sound sound;
  Key keys[32];int count;
  bool pedal[8],playing,recording,dirty,alternate,picker,gate,sets,stepStrike;
  u8 page,slot,half,mode,bank,source,bus,focus,dir,monitor;
  int assign,pending,phase,beat,held,last,notice;
  // Resolve the target on press. The visible beat may move before release.
  bool overview,edited;
  int window,heldCell,heldTicks;
  u8 lastVelocity;
  int visibleBeat()const{return playing?beat/4:window;}
  Step& editCell(){return song.track[heldCell/160][(heldCell/32)%5][heldCell%32];}
  u8 dest[128],vel[128];
  Part& part(){return rack.part[slot];}
  Step& step(int i){return song.track[slot][song.pattern[slot]][i];}
  void select(int s){slot=s;half=s/8;assign=-1;}
  void nav(int p){page=p;picker=false;assign=pending=held=-1;notice=0;}
  void panic(){
    playing=gate=stepStrike=recording=false;phase=beat=count=0;
    for(auto& p:pedal)p=false;
    sound.clear();held=-1;dirty=true;
  }
  void init(){
    __builtin_memset(this,0,sizeof *this);
    rack.preset(0);song.preset(0);nav(0);last=60;lastVelocity=96;mode=1;dirty=true;
  }
  void start(){
    window=visibleBeat();playing=!playing;phase=beat=0;stepStrike=gate=playing;
    if(!playing)recording=false;
  }
  static int index(int i){return (4-i/8)*8+i%8;}
  int choice(int pad)const{
    return pad>=32?64+pad-32:bank==0?pad:bank==1?pad+32:pad+32*(pad&1);
  }
  void record(Step& cell,int note,int velocity){
    for(auto& hit:cell.hits)if(hit.note==note+1){hit.velocity=velocity;return;}
    for(auto& hit:cell.hits)if(!hit.note){hit={u8(note+1),u8(velocity)};return;}
    notice=1;
  }
  void stepPress(int i){
    if(held>=0)return;
    if(overview&&i>=32){window=i%8;return;}
    if(!overview&&i<8){select(half*8+i);return;}
    if(overview)select(half*8+i%8);
    held=i;
    int pos=overview?4*visibleBeat()+i/8:i-8;
    heldCell=slot*160+song.pattern[slot]*32+pos;
    heldTicks=0;edited=count!=0;
    for(int j=count-1;j>=0;--j)record(editCell(),keys[j].pitch,keys[j].vel);
  }
  void stepRelease(int i){
    if(held!=i)return;
    if(!edited&&heldTicks<750){
      Step& cell=editCell();
      if(cell.hits[0].note)cell={};
      else record(cell,last,lastVelocity);
    }
    held=-1;
  }
  void drop(int p){for(int i=p+1;i<count;++i)keys[i-1]=keys[i];--count;}
  void key(int src,int n,int v){
    for(int i=0;i<count;++i)if(keys[i].src==src&&keys[i].pitch==n){
      if(!v&&pedal[src]){keys[i].up=true;return;}
      drop(i);break;
    }
    if(!v)return;
    last=n;lastVelocity=v;
    if(count==32)drop(0);
    keys[count++]={u8(n),u8(src),u8(v),false,true};
    if(held>=0){edited=true;record(editCell(),n,v);}
    else if(recording&&playing)record(step(beat),n,v);
  }
  void input(int src,int cc,int value){
    if(cc==64){
      pedal[src]=value>=64;
      if(!pedal[src])for(int i=count-1;i>=0;--i)if(keys[i].src==src&&keys[i].up)drop(i);
    }
    if(cc==120||cc==123){
      pedal[src]=false;
      for(int i=count-1;i>=0;--i)if(keys[i].src==src)drop(i);
    }
    if(cc==7)part().gain=value;
  }
  int writer(int ch)const{
    for(int s=0;s<16;++s)for(int k=0;k<2;++k)if(rack.part[s].tx[k]==ch)return s;
    return -1;
  }
  void tdm(int ch){
    const int kind=dir/2;
    u8& value=(dir&1)?part().rx[kind]:part().tx[kind];
    if(value==ch){value=0;return;}
    for(auto& t:rack.part){
      if(t.tx[1-kind]==ch||t.rx[1-kind]==ch||(!(dir&1)&&t.tx[kind]==ch)){
        notice=2;return;
      }
    }
    value=ch;
  }
  void apply(){
    if(pending<0)return;
    const int j=pending%8,action=pending/8;
    if(sets){
      if(action!=3)rack.preset(j);
      if(action!=2)song.preset(j);
      if(action==1)alternate=true;
      if(action==0)alternate=false;
    }else if(action==0){
      if(!memory[j].part[0].poly){notice=3;return;}
      rack=memory[j];
    }else if(action==1)memory[j]=rack;
    else if(action==2){
      if(!takes[j].bpm){notice=3;return;}
      takes[j].recall(song);
    }else if(!takes[j].save(song)){notice=4;return;}
    if(sets||!(action&1))panic();
    pending=-1;notice=5;
  }
  void files(int i){
    if(i<32)pending=i;
    else if(i<35)bank=i-32;
    else if(i==35){sets=!sets;pending=-1;}
    else if(i==38)pending=-1;
    else if(i==39)apply();
  }
  void functionB(int i){
    if(i>=32){mode=i-32;focus=0;return;}
    Part& t=part();
    if(mode==1||mode==6){
      if(i<24)t.active^=1u<<(i-8);
      else t.poly=i-23;
    }else if(mode==2||mode==5){
      const int j=mode==2?0:4;
      if(i<16){focus=i%4;if(i<12)t.enabled^=1u<<(j+focus);}
      else if(i<24)t.fx[j+focus]=i-16;
      else if(i<26){
        int next=bound(focus+(i==24?-1:1),0,3);
        u8 tmp=t.fx[j+focus];t.fx[j+focus]=t.fx[j+next];t.fx[j+next]=tmp;
        if(((t.enabled>>(j+focus))^(t.enabled>>(j+next)))&1)t.enabled^=(1u<<(j+focus))|(1u<<(j+next));
        focus=next;
      }else if(i==26)t.enabled&=~(1u<<(j+focus));
      else if(i==27)t.fx[j+focus]=focus;
      else t.gain=bound(t.gain+(i==28?-12:i==29?-1:i==30?1:12),0,127);
    }else if(mode==7){
      if(i<12)dir=i-8;
      else if(i==12||i==13)bus=i-12;
      else if(i>=16)tdm(1+bus*16+i-16);
    }else{
      if(i<16)focus=i-8;
      else if(i<24)t.enabled^=1u<<(i-16);
      else if(i==24){
        if(mode==0){if(!focus)rack.follow=false;t.ins^=1u<<focus;}
        if(mode==3)t.returns^=1u<<focus;
        if(mode==4)t.outs^=1u<<focus;
      }else if(i==25)monitor=focus;
      else if(i==26)t.muted=!t.muted;
      else if(i==27)t.enabled=0;
      else if(i==28)rack.follow=!rack.follow;
      else if(i==29)t.skip=!t.skip;
      else if(i==30){dir=mode==0?1:mode==3?3:2;mode=7;}
      else if(i==31)alternate=false;
    }
  }
  void pad(int i,bool on){
    if(!on){if(page==2)stepRelease(i);return;}
    if(picker){if(i<7)nav(i);else picker=false;return;}
    notice=0;
    if(page==1&&assign>=0){
      if(assign<16)part().layer[assign]=choice(i);
      else if(i<8)part().fx[assign-16]=i;
      else if(i==32)part().enabled&=~(1u<<(assign-16));
      else if(i!=39)return;
      assign=-1;return;
    }
    if(page==2){stepPress(i);return;}
    if(page<2&&i<8){select(half*8+i);return;}
    Part& t=part();
    if(page==0){
      if(alternate)functionB(i);
      else if(i<24)t.active^=1u<<(i-8);
      else if(i<32)t.poly=i-23;
      else t.enabled^=1u<<(i-32);
    }else if(page==1){
      if(i<32)assign=i-8;
      else if(i<35)bank=i-32;
    }else if(page==3){
      if(i<8)source=i;
      else if(i<24){
        if(!source)rack.follow=false;
        rack.part[i-8].ins^=1u<<source;
      }else if(i<32)rack.direct[source]^=1u<<(i-24);
      else t.enabled^=1u<<(i-32);
    }else if(page==4){
      if(i<16)select(i);
      else if(i<24)t.returns^=1u<<(i-16);
      else if(i<32)t.outs^=1u<<(i-24);
      else t.enabled^=1u<<(i-32);
    }else if(page==5)files(i);
    else if(i<8)monitor=i;
    else if(i<16)song.bpm=60+20*(i-8);
    else if(i<32)rack.part[i-16].muted=!rack.part[i-16].muted;
    else if(i==32)rack.follow=!rack.follow;
    else if(i==33){alternate=!alternate;nav(0);}
    else if(i==39)panic();
  }
  void panel(int n,bool on){
    if(n<40){pad(index(n),on);return;}
    if(!on)return;
    if(n==66&&page==2&&!picker){overview=!overview;held=-1;}
    else if(n>=64&&n<70)nav(n-64);
    else if(n==70||n==71)half=n-70;
    else if(n==98)picker=!picker;
    else if(n==81)panic();
    else if(n==91)start();
    else if(n==93)recording=!recording;
    else if(n>=82&&n<=86){
      if(page==2){
        if(overview&&n==86)overview=false;
        else if(overview)window=(window&4)+n-82;
        else song.pattern[slot]=n-82;
      }
      else if(n==82)half^=1;
      else if(n==83||n==84)select((slot+(n==83?15:1))&15);
      else if(n==85){
        if(page==0)alternate=!alternate;
        else if(page==3)rack.follow=!rack.follow;
        else{assign=pending=-1;picker=false;}
      }else if(page==5)apply();
      else if(page==1&&assign>=0){
        if(assign<16){part().layer[assign]=255;part().active&=~(1u<<assign);}
        else part().enabled&=~(1u<<(assign-16));
        assign=-1;
      }
    }
  }
  int event(int code,int value){
    if(code<0||value<0||value>127)return mm::BadValue;
    const int n=code&255,cable=code>>16,status=code<128?144:(code>>8)&240;
    if(n>127||cable>8)return mm::BadCommand;
    dirty=true;
    if(cable==1){
      if(status==176&&n>=48&&n<=55){
        int delta=value>63?value-128:value;
        if(page==2&&n==55)song.bpm=bound(song.bpm+delta,30,300);
        else{auto& gain=rack.part[half*8+n-48].gain;gain=bound(gain+delta*3,0,127);}
      }else if(status==144||status==128)panel(n,status==144&&value);
    }else{
      int src=cable>1?cable-1:0;
      if(status==144||status==128)key(src,n,status==144?value:0);
      if(status==176)input(src,n,value);
    }
    return mm::Ok;
  }

  // Reconcile on input changes. Retained registers keep phase and envelope.
  struct Notes {
    int used;u8 pitch[8],velocity[8];bool fresh[8];
    void add(int k,int v,int limit,bool strike){
      if(used>=limit||k<0||k>127)return;
      for(int j=0;j<used;++j)if(pitch[j]==k)return;
      fresh[used]=strike;pitch[used]=k;velocity[used++]=v;
    }
  };
  void sync(){
    Notes selected[16]={};
    for(auto& v:sound.voices)v.wanted=false;
    for(int k=0;k<128;++k)dest[k]=vel[k]=0;
    for(int i=0;i<count;++i){
      auto& key=keys[i];
      dest[key.pitch]|=rack.direct[key.src];vel[key.pitch]=key.vel;
    }
    for(int i=0;i<16;++i){
      auto& t=rack.part[i];
      auto& a=selected[i];
      if(t.muted)continue;
      for(int j=count-1;j>=0;--j){
        auto& k=keys[j];
        bool hit=!k.src&&rack.follow?i==slot:bool(t.ins&(1<<k.src));
        if(hit)a.add(k.pitch,k.vel,t.poly,k.fresh);
      }
      if(playing&&gate&&!t.skip)
        for(auto h:song.track[i][song.pattern[i]][beat].hits)if(h.note)a.add(h.note-1,h.velocity,t.poly,stepStrike);
    }
    for(int i=0;i<16;++i){
      auto& t=rack.part[i];auto& a=selected[i];
      if(t.muted)continue;
      if(t.rx[0]){
        int src=writer(t.rx[0]);
        if(src>=0&&src!=i){
          const auto& b=selected[src];
          for(int k=0;k<b.used;++k)a.add(b.pitch[k],b.velocity[k],t.poly,b.fresh[k]);
        }
      }
      for(int j=0;j<a.used;++j){
        int v=a.velocity[j];int n=t.midi(a.pitch[j],v);
        if(n<0||n>127)continue;
        for(int p=0;p<16;++p)if(t.active&(1u<<p)){
          u8 program=t.layer[p];
          if(program>=72)continue;
          if(program>=64){
            dest[n]|=1u<<(program-64);vel[n]=v;continue;
          }
          Voice* next=nullptr;bool retained=false;
          for(auto& voice:sound.voices){
            if(voice.velocity&&voice.slot==i&&voice.stop==p&&voice.key==n&&voice.program==program){next=&voice;retained=true;break;}
            if(!voice.wanted&&(!next||(next->velocity&&!voice.velocity)))next=&voice;
          }
          // A held or stolen key must not restart a drum when other controls change.
          if(patch[program].kit&&!a.fresh[j]&&!retained)continue;
          if(!next){notice=6;continue;}
          if(!retained){
            *next={};next->slot=i;next->stop=p;next->key=n;next->program=program;next->mod=n+1;
          }
          next->strike=a.fresh[j];
          next->velocity=v;next->wanted=true;
        }
      }
    }
    sound.active=0;
    for(auto& v:sound.voices)if(!v.wanted)v.velocity=0;else sound.active|=1u<<v.slot;
    for(int i=0;i<count;++i)keys[i].fresh=false;
    stepStrike=false;dirty=false;
  }
  // Bytes 0..39 and the button addresses are real cable-1 LEDs.
  // High bit marks a bright pad. Other positions are monitor metadata only.
  unsigned paint(int i){
    Part& t=part();
    int k=i%8;
    auto light=[](int colour,bool on){return colour+(on?128:0);};
    auto slots=[&](){return light(32,half*8+i==slot);};
    auto fx=[&](int p){return light(p<4?48:56,t.enabled&(1<<p));};
    if(picker)return i<7?light(36,i==page):0;
    if(page==1&&assign>=0){
      if(assign<16)return light(i<32?32:56,choice(i)==t.layer[assign]);
      return i<8?light(48,t.fx[assign-16]==i):(i==32||i==39?56:0);
    }
    if(page==2&&overview){
      if(i>=32)return light(8,visibleBeat()==k);
      int target=half*8+k,pos=visibleBeat()*4+i/8;
      if(playing&&beat==pos)return 131;
      return light(target==slot?32:48,song.track[target][song.pattern[target]][pos].hits[0].note);
    }
    if(page<3&&i<8)return slots();
    if(page==0||page==1){
      if(page==1&&i>=32)return k<3?light(8,k==bank):0;
      if(!page&&alternate){
        if(i>=32)return light(36,k==mode);
        if(mode==2||mode==5){
          int first=mode==2?0:4;
          if(i<12)return fx(i-8+first);
          if(i<16)return light(36,i-12==focus);
          if(i<24)return light(48,t.fx[first+focus]==k);
          return 8;
        }
        if(mode==7){
          if(i<12)return light(36,k==dir);
          if(i<16)return i<14?light(8,k-4==bus):0;
          int ch=bus*16+i-15;
          return light(writer(ch)<0?36:8,((dir&1)?t.rx:t.tx)[dir/2]==ch);
        }
        if(mode!=1&&mode!=6){
          int mask=mode==0?t.ins:mode==3?t.returns:t.outs;
          if(i<16)return light(k==focus?8:32,mask&(1<<k));
          if(i<24)return fx(k);
          if(k==0)return light(32,mask&(1<<focus));
          if(k==2)return light(56,t.muted);
          if(k==4)return light(48,rack.follow);
          if(k==5)return light(8,!t.skip);
          return 36;
        }
      }
      if(i<24)return t.layer[i-8]==255?0:light(t.layer[i-8]>=64?56:32,t.active&(1u<<(i-8)));
      if(i<32&&page==0)return light(8,k<t.poly);
      return fx(k);
    }
    if(page==2){
      int j=i-8;return playing&&beat==j?131:light(8,step(j).hits[0].note);
    }
    if(page==3){
      if(i<8)return light(36,i==source);
      if(i<24)return light(32,!source&&rack.follow?slot==i-8:bool(rack.part[i-8].ins&(1<<source)));
      if(i<32)return light(56,rack.direct[source]&(1<<k));
      return fx(k);
    }
    if(page==4){
      if(i<16)return light(32,i==slot);
      if(i<24)return light(48,t.returns&(1<<k));
      if(i<32)return light(36,t.outs&(1<<k));
      return fx(k);
    }
    if(page==5){
      if(i<32)return light(i<16?32:36,pending==i||(!sets&&((i<8&&memory[k].part[0].poly)||(i>=16&&i<24&&takes[k].bpm))));
      if(k<3)return light(8,bank==k);
      return k==3?light(36,sets):k==6?56:k==7?light(32,pending>=0):0;
    }
    if(i<8)return light(36,monitor==i);
    if(i<16)return light(8,song.bpm==60+20*k);
    if(i<32)return light(56,rack.part[i-16].muted);
    return k==0?light(48,rack.follow):k==1?light(32,alternate):k==7?56:0;
  }
  void view(u8* m){
    for(int i=0;i<128;++i)m[i]=0;
    for(int i=0;i<40;++i)m[index(i)]=paint(i);
    m[40]=page;m[41]=alternate;m[42]=mode;m[43]=slot;m[44]=half;m[45]=part().poly;
    m[46]=bank;m[47]=assign+1;m[48]=source;m[49]=song.pattern[slot];m[50]=beat;
    m[51]=focus;m[52]=monitor;m[53]=song.bpm;m[54]=song.bpm>>8;
    m[55]=picker;m[56]=dir;m[57]=bus;m[58]=pending+1;m[59]=sets;
    m[60]=notice;m[61]=rack.follow;m[62]=part().enabled;m[63]=count;
    if(page<6)m[64+page]=1;
    m[70+half]=1;
    m[72]=overview;m[73]=visibleBeat();
    // Expose the eight repeating key roles after the slot's MIDI transposition.
    for(int p=0;p<16;++p)if((part().active&(1u<<p))&&part().layer[p]<64&&patch[part().layer[p]].kit){
      for(int i=0;i<8;++i){
        int v=96;
        m[74+i]=1+(kit::SoundKitModule::drumIndex(part().midi(i,v))&7);
      }
      break;
    }
    if(page==2)m[82+(overview?visibleBeat()%4:m[49])]=1;
    else if(!page)m[85]=alternate;
    m[91]=playing;m[93]=recording;
    for(int j=0;j<16;++j)m[96+j]=part().layer[j];
    for(int j=0;j<8;++j){m[112+j]=part().fx[j];m[120+j]=rack.part[half*8+j].gain;}
    m[94]=part().active;m[95]=part().active>>8;
  }
  void render(short* out,u8* feedback,u8* destinations,u8* velocities){
    if(held>=0&&heldTicks<750)++heldTicks;
    if(dirty){
      sync();view(feedback);
      __builtin_memcpy(destinations,dest,128);
      __builtin_memcpy(velocities,vel,128);
    }
    sound.work(rack.part,out,monitor);
    if(playing){
      phase+=song.bpm;
      if(phase>=22500){phase-=22500;beat=(beat+1)&31;stepStrike=gate=dirty=true;}
      else if(gate&&phase>=17000){gate=false;dirty=true;}
    }
  }
};
