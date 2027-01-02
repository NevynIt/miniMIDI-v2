'use strict';
// Shared freestanding reference kernels for Arm and WebAssembly.
const ArmStudy=(()=>{
  // Embed the precise header in source identities and self-contained probes.
  // Existing low-level translation units keep their original ABI and identity.
  const include=/^[ \t]*#[ \t]*include[ \t]*[<"]minimidi\.hpp[>"][^\n]*/gm;
  const expanded=text=>text.replace(include,()=>globalThis.miniMidiHeader);
  const table=(n,f)=>Array.from({length:n},(_,i)=>(i%12?'':'\n  ')+Math.round(f(i))).join(',');
  const sine=table(256,i=>32767*Math.sin(i*Math.PI/128));
  const increments=table(128,i=>2**32*440*2**((i-69)/12)/48000);
  function oscillator(t,p){
    switch(p.engine){
      case 'FM':return `// Two operators. The modulation index decays with the strike.
const unsigned modStep=(step>>8)*${Math.round(p.ratio*2.56)}u;
const int amount=(bright*${p.index})>>15;
for(int i=0;i<32;++i){
  phase+=step; aux+=modStep;
  int offset=(wave[aux>>24]*amount)>>15;
  mix[i]+=((wave[((phase>>24)+offset)&255]*amp)>>17);
}`;
      case 'Additive':{
        const sum=p.weights.reduce((x,y)=>x+y);
        return `// Harmonics above Nyquist drop out.
for(int i=0;i<32;++i){
  phase+=step;
  int sample=${p.weights.map((w,j)=>w?`(step<${Math.floor(2147483648/(j+1))}u?wave[(phase*${j+1}u)>>24]*${Math.round(1024*w/sum)}:0)`:'').filter(Boolean).join('\n      +')};
  mix[i]+=((sample>>10)*amp)>>17;
}`;
      }
      case 'Subtractive':return `// Pulse / saw mix into two cascaded one-pole filters.
const int cutoff=${p.cutoff}+((bright*${p.sweep})>>15);
for(int i=0;i<32;++i){
  phase+=step;
  int ramp=(int)(phase>>16)-32768;
  int pulse=ramp<0?-32767:32767;
  int x=(ramp*${256-Math.round(2.56*p.pulse)}+pulse*${Math.round(2.56*p.pulse)})>>8;
  v[4]+=((x-v[4])*cutoff)>>8;
  v[8]+=((v[4]-v[8])*cutoff)>>8;
  mix[i]+=(v[8]*amp)>>17;
}`;
      case 'Percussion':return `// Pitched transient and reproducible noise.
const unsigned base=(step>>8)*${Math.round(p.tone*2.56)}u;
const int noise=${p.noise};
const unsigned sweep=(base/32768u)*((bright*bright)>>15);
for(int i=0;i<32;++i){
  phase+=base+(sweep>>8)*${Math.round(p.bend*2.56)}u;
  aux=1664525u*aux+1013904223u;
  int x=(int)(aux>>16)-32768;
  int sample=(x*(noise*256/100)+wave[phase>>24]*(256-noise*256/100))>>8;
  mix[i]+=(sample*amp)>>17;
}`;
    }
  }
  // The keyboard and ordinary rack modules call exactly the same per-note code.
  // Keep the 5 state words with the voice so each slot has an independent tail.
  function kitVoice(p){
    return `  // APC Classic / R68 mapping. Keys 36..99 cover all eight tunings.
  static unsigned drumIndex(unsigned key) noexcept {return (key+64-36)&63;}
  template<class Output>
  static bool playVoice(Output* buf,int* state,int key,int velocity,bool hit,const short* wave) noexcept {
    unsigned phase=hit?0:state[0],partial=hit?0:state[1];
    unsigned random=hit?drumIndex(key)+1:state[2];
    int low=hit?0:state[3],level=hit?32767:state[4];
    if(!level)return false;
    constexpr int pitch[]={60,198,3080,730,139,371,1040,1860};
    constexpr int tune[]={128,93,158,112,188,78,144,211};
    constexpr int ratio[]={512,404,379,424,393,378,557,601};
    constexpr int decay[]={13,18,60,55,14,9,36,6};
    const int index=drumIndex(key),role=index&7;
    const bool electronic=${p.kit===2};
    // Q32 phase increments at 48 kHz, tuning in units of 1/128.
    unsigned f=pitch[role]*tune[index>>3]*699u;
    if(electronic)f+=f>>2;
    const int fast=level*level>>15;
    const int bend=fast*fast>>15;
    if(role==0)f+=(f>>(electronic?12:13))*bend;
    if(role==1||role==4)f+=(f>>16)*fast;
    const unsigned g=(f>>8)*(ratio[role]+(electronic?29:0));
    const int fall=decay[role]+(electronic?decay[role]/2:0);
    const int drop=(level*fall+1023)>>10;
    for(int i=0;i<32;++i){
      phase+=f;
      partial+=g;
      const int a=wave[phase>>24],b=wave[partial>>24];
      int sample;
      switch(role){
        case 0: sample=a+(b*bend>>17);break;                    // kick
        case 3: sample=(a+b)>>1;break;                          // rim
        case 4: sample=(3*a+b)>>2;break;                        // tom
        case 5: sample=(a+3*b)>>2;break;                         // bell
        case 6: sample=(3*a+(b*fast>>15))>>2;break;             // wood
        default:{
          random=1664525u*random+1013904223u;
          const int white=int(random>>16)-32768;
          low+=(white-low)>>1;
          const int air=white-low;
          const int metal=((phase^partial)>>31)?8192:-8192;
          if(role==1)sample=(a+b+2*white)>>2;                  // snare
          else if(role==2)sample=air+metal;                     // hat
          else sample=air+((a+b)>>3)+(metal>>1);               // crash
          break;
        }
      }
      const int volume=((level-((drop*i)>>5))*velocity)>>7;
      buf[i]=buf[i]+((sample*volume)>>17);
    }
    state[0]=int(phase);state[1]=int(partial);state[2]=int(random);
    state[3]=low;state[4]=level-drop;
    return state[4]!=0;
  }
`;
  }
  // Adapt the MM2 clip voice to a held-note window. p[3] is a borrowed
  // descriptor for this block, supplied only by the compiled rack's storage HAL.
  function sampleVoice(mode){
    const stream=mode==='stream'
    return `constexpr bool stream=${stream}, loop=${mode==='loop'};
constexpr unsigned voices=stream?1:4;
if(!c.p[3])return;
auto *media=reinterpret_cast<volatile unsigned*>(static_cast<unsigned>(c.p[3]));
auto *pcm=reinterpret_cast<const short*>(static_cast<unsigned>(c.p[3])+32);
const unsigned length=media[0], rate=media[1], cap=media[2], root=media[3];
if(!length||!cap||root>127)return;
static constexpr unsigned ratios[]={${Array.from({length:255},(_,i)=>Math.max(1,Math.min(131072,Math.round(4096*2**((i-127)/12)))))}};
int *s=c.state;
for(unsigned key=0;key<128;key++){
  const int v=c.a->notes[key];
  const unsigned bit=1u<<(key%32);
  int& mask=s[key/32];
  if(!v){mask&=~bit;continue;}
  if(mask&bit)continue;
  mask|=bit;
  unsigned pick=voices;
  for(unsigned i=0;i<voices;i++){
    int *old=s+8+i*6;
    if(old[2]&&old[1]==int(key)){pick=i;break;}
    if(!old[2])pick=i;
  }
  if(pick==voices)pick=unsigned(s[4]++)%voices;
  int *voice=s+8+6*pick;
  voice[0]=0;voice[1]=int(key);voice[2]=v;voice[3]=0;voice[4]=0;
  unsigned base=(rate*4096+24000)/48000;
  voice[5]=stream?base:(base*ratios[127+key-root]+2048)>>12;
  if(stream)s[5]=0;
  if(stream&&length>cap&&media[5]){
    media[5]=0;
    media[6]=media[6]+1;
  }
}
if(stream&&media[7]!=media[6])return;
const unsigned ready=media[4];
int mix[32];for(int j=0;j<32;j++)static_cast<volatile int*>(mix)[j]=0;
for(unsigned i=0;i<voices;i++){
  int *v=s+8+i*6;
  if(!v[2])continue;
  if(!stream&&!c.a->notes[v[1]]&&!v[3])v[3]=256;
  unsigned at=unsigned(v[0]),frac=unsigned(v[4]),step=unsigned(v[5]);
  unsigned cursor=stream?unsigned(s[5]):0;
  for(unsigned j=0;j<32;j++){
    if(at>=length){
      if(loop){while(at>=length)at-=length;}
      else{v[2]=0;break;}
    }
    unsigned next=at+1;
    if(next>=length)next=loop?0:at;
    if(at>=ready||next>=ready)break;
    const unsigned idx=stream?cursor:at;
    const unsigned other=stream?(next==at?cursor:(cursor+1==cap?0:cursor+1)):next;
    int x=(int(pcm[idx])*(4096-int(frac))+int(pcm[other])*int(frac))>>12;
    x=(x*v[2])>>7;
    if(v[3]){x=(x*v[3])>>8;if(!--v[3]){v[2]=0;break;}}
    mix[j]+=x;
    frac+=step;at+=frac>>12;
    if(stream){cursor+=frac>>12;if(cursor>=cap)cursor-=cap;}
    frac&=4095;
  }
  v[0]=int(at);v[4]=int(frac);
  if(stream)s[5]=int(cursor);
  if(stream&&length>cap)media[5]=at>length?length:at;
}
for(int j=0;j<32;j++)c.out->audio[j]=clip((mix[j]*c.control<0>())/100);`
  }
  function voice(t){
    const p=t.patch;
    if(!p)throw Error('Missing synthesis patch for '+t.name);
    const slope=p.kit?0:Math.ceil(32767/p.decay);
    return `// ${p.engine} · ${t.name} · four independent voices at 48 kHz.
// A free voice takes the next key. A new note may replace a release tail.
copyNotes(c.a,c.second);
for(int key=0;key<128;++key) if(c.a->notes[key]){
  int* freeVoice=nullptr;
  bool held=false;
  for(int j=0;j<4;++j){
    int* v=c.state+9*j;
    if(v[0]==key+1&&v[5]) held=true;
    if(!v[0]||(!freeVoice&&!v[5])) freeVoice=v;
  }
  if(!held&&freeVoice){
    int* v=freeVoice;
    v[0]=key+1; v[1]=0; v[2]=key+1; v[3]=0; v[4]=0;
    v[5]=1; v[6]=0; v[7]=c.a->notes[key]; v[8]=0;
  }
}
volatile int mix[32];
for(int i=0;i<32;++i)mix[i]=0;
for(int j=0;j<4;++j){
  int* v=c.state+9*j;
  if(!v[0])continue;
  const int key=v[0]-1;
${p.kit?`  // The upstream controller owns the sustain gate. A held key never
  // restarts a decayed hit. Use the same voice slots as the other synths.
  if(!c.a->notes[key]){v[0]=v[5]=0;continue;}
  int state[5]={v[1],v[2],v[3],v[4],v[8]};
  playVoice(mix,state,key,limit(v[7],0,127),!v[6],wave);
  v[1]=state[0];v[2]=state[1];v[3]=state[2];v[4]=state[3];v[8]=state[4];
  v[6]=1;`:`  if(!c.a->notes[key])v[5]=0;
  int envelope=v[3];
  const int age=v[6];
  const int bright=limit(32767-limit(age-${p.attack},0,8192)*${slope},0,32767);
  if(!v[5]){
    envelope-=330;
    if(envelope<=0){v[0]=0;continue;}
  }else if(age<${p.attack})envelope=limit(envelope+${Math.ceil(32767/p.attack)},0,32767);
  else envelope=limit(bright,${Math.round(32767*p.sustain/100)},32767);
  v[3]=envelope;
  if(age<${p.decay+1})++v[6];
  const int amp=(envelope*limit(v[7],0,127))>>7;
  unsigned phase=(unsigned)v[1],aux=(unsigned)v[2];
  const unsigned step=steps[key];
  ${oscillator(t,p).replaceAll('\n','\n  ')}
  v[1]=(int)phase;v[2]=(int)aux;`}
}
const int level=(limit(c.p[0]>>10,0,100)*32768+50)/100;
for(int i=0;i<32;++i)c.out->audio[i]=clip((mix[i]*level)>>15);
`;
  }
  function kernel(key){
    const t=RackModel.types[key];
    const math={add:'x+y',subtract:'x-y',multiply:'(int)(((long long)x*y)>>10)',min:'x<y?x:y',max:'x>y?x:y'};
    if(t.op) return 'int x=c.p[0], y=c.p[1];\nc.out->value = '+math[key]+';';
    if(t.patch?.sample)return sampleVoice(t.patch.sample);
    if(t.kind==='generator')return voice(t);
    if(key==='sequencer') return `// One velocity plane per step. Modes: stop, play, overdub, replace, erase, live.
int step=c.state[1],phase=c.state[0],length=limit(c.p[1]>>10,1,32);
if(step>=length)step=0;
int mode=limit(c.p[3]>>10,0,5);
if(c.b->value)mode=limit(c.b->value>>10,0,5);
// Live follows the key gate. The controller can supply an explicit sequence.
// Park the playhead without recording into or clearing the saved steps.
if(mode==5){
  copyNotes(c.a,c.out);
  c.out->value=0;
  c.state[0]=c.state[1]=c.state[2]=0;
  return;
}
auto* plane=(unsigned char*)(c.state+4+step*32);
const bool first=!c.state[2]||step!=c.state[2]-1;
const bool open=mode>0&&mode<4&&phase<225*(c.p[2]>>10);
for(int n=0;n<128;++n){
  if(mode==4||(mode==3&&first))plane[n]=0;
  if((mode==2||mode==3)&&c.a->notes[n])plane[n]=c.a->notes[n];
  c.out->notes[n]=open?plane[n]:0;
}
c.out->value=(step+1)*1024;
c.state[2]=step+1;
if(!mode){ c.state[0]=c.state[1]=c.state[2]=0; return; }
phase+=limit(c.p[0]>>10,30,300);
if(phase>=22500){phase-=22500;if(++step>=length) step=0;c.state[2]=0;}
c.state[0]=phase;c.state[1]=step;`;
    if(key==='midiChannel')return `// Remember held keys in arrival order, including stolen notes.
auto* held=(unsigned char*)c.state;
auto* seen=held+128;
int count=0;
for(int n=0;n<128&&held[n];++n){
  int key=held[n]-1;
  if(c.a->notes[key])held[count++]=held[n];
}
for(int i=0;i<128;++i){
  if(c.a->notes[i]&&!seen[i])held[count++]=i+1;
  seen[i]=c.a->notes[i];
  c.out->notes[i]=0;
}
if(count<128)held[count]=0;
int remaining=limit(c.p[0]>>10,1,8);
const int policy=c.p[1]>>10;
for(int i=0;i<(policy?128:count)&&remaining;++i){
  int n=policy==1?i:policy==2?127-i:held[count-1-i]-1;
  if(seen[n]){c.out->notes[n]=seen[n];--remaining;}
}`;
    if(key==='split') return `int split=c.p[0]>>10;
for(int i=0;i<128;++i){
  c.out->notes[i]=i<split?c.a->notes[i]:0;
  c.second->notes[i]=i>=split?c.a->notes[i]:0;
}`;
    if(key==='gate') return `copyNotes(c.a,c.second);
int open=0;
for(int i=0;i<128;++i) open|=c.a->notes[i];
int gain=open?100:100-(c.p[0]>>10);
for(int i=0;i<32;++i)
  c.out->audio[i]=clip(c.b->audio[i]*gain/100);`;
    if(key==='transpose') return `for(int i=0;i<128;++i){
  int from=i-(c.p[0]>>10);
  c.out->notes[i]=from>=0&&from<128?c.a->notes[from]:0;
}`;
    if(key==='cc') return 'c.out->value=c.a->value;  // scaled host control';
    if(key==='filter') return `int low=c.p[0]>>10, high=c.p[1]>>10;
for(int i=0;i<128;++i)
  c.out->notes[i]=i>=low&&i<=high?c.a->notes[i]:0;`;
    if(key==='scale') return `// Snap down to the major or natural minor scale.
int root=limit(c.p[0]>>10,0,11), mask=c.p[1]?0x5ad:0xab5;
for(int i=0;i<128;++i) c.out->notes[i]=0;
int degree=root?12-root:0;
for(int i=0;i<128;++i){
  int note=i>0&&!(mask&(1<<degree))?i-1:i;
  if(c.out->notes[note]<c.a->notes[i]) c.out->notes[note]=c.a->notes[i];
  if(++degree==12) degree=0;
}`;
    if(key==='arp') return `// Ascending eighth notes at 1,500 blocks per second.
int count=0;
for(int i=0;i<128;++i){ count+=c.a->notes[i]!=0; c.out->notes[i]=0; }
if(!count){ c.state[0]=c.state[1]=0; return; }
if(c.state[1]>=count) c.state[1]=0;
int index=c.state[1];
for(int i=0;i<128;++i) if(c.a->notes[i]&&index--==0) c.out->notes[i]=c.a->notes[i];
c.state[0]+=limit(c.p[0]>>10,30,300);
if(c.state[0]>=45000){ c.state[0]-=45000; ++c.state[1]; }`;
    if(key==='analysis')return `// Schmitt gate with release hold or a bank of twelve Goertzel detectors.
// Decimate 8:1. One 1,024-sample analysis window spans about 171 ms.
static constexpr int coeff[12]={${Array.from({length:12},(_,i)=>Math.round(32768*Math.cos(2*Math.PI*110*2**(i/12)/6000)))}};
static constexpr int trig[12]={${Array.from({length:12},(_,i)=>Math.round(32768*Math.sin(2*Math.PI*110*2**(i/12)/6000)))}};
int peak=0;
for(int i=0;i<32;++i){int v=c.a->audio[i];if(v<0)v=-v;if(v>peak)peak=v;}
const int threshold=32768*(c.p[0]>>10)/100;
if(c.p[2]){
  for(int i=0;i<32;i+=8){
    int x=0;for(int j=0;j<8;++j)x+=c.a->audio[i+j];
    for(int k=0;k<12;++k){
      int a=c.state[2*k],b=c.state[2*k+1];
      c.state[2*k]=limit((x>>13)+((coeff[k]*a)>>14)-b,-65535,65535);
      c.state[2*k+1]=a;
    }
  }
  if((c.state[24]+=4)>=1024){
    c.state[24]=0;
    for(int k=0;k<12;++k){
      int a=c.state[2*k],b=c.state[2*k+1];
      int real=(a-((coeff[k]*b)>>15))>>2, imag=(b*trig[k])>>17;
      unsigned energy=(unsigned)(real*real)+(unsigned)(imag*imag);
      int level=0;
      for(int bit=128;bit;bit>>=1){int v=level+bit;if((unsigned)(v*v)*256<=energy)level=v;}
      c.state[25+k]=level*256>=threshold?limit(level,1,127):0;
      c.state[2*k]=c.state[2*k+1]=0;
    }
  }
}else if(peak>=threshold||(c.state[38]&&peak>=threshold*3/4)){
  c.state[37]=(c.p[3]>>10)*3/2;
  c.state[38]=limit(peak>>8,1,127);
}else if(c.state[37])--c.state[37];else c.state[38]=0;
for(int n=0;n<128;++n){
  int k=n-(c.p[1]>>10);
  c.out->notes[n]=c.p[2]?(k>=0&&k<12?c.state[25+k]:0):(k==0?c.state[38]:0);
}
c.out->value=peak;`;
    // The mono Q15 ABI has room for a second plane in the unused MIDI bytes.
    if(key==='audioMux') return `// A = left. Right occupies bytes 64..127, little endian.
for(int i=0;i<32;++i){
  c.out->audio[i]=c.a->audio[i];
  unsigned v=(unsigned short)c.b->audio[i];
  c.out->notes[2*i]=(unsigned char)v;
  c.out->notes[2*i+1]=(unsigned char)(v>>8);
}`;
    if(key==='audioDemux') return `// Unpack the two Q15 planes.
for(int i=0;i<32;++i){
  c.out->audio[i]=c.a->audio[i];
  c.second->audio[i]=(short)(c.a->notes[2*i]|(c.a->notes[2*i+1]<<8));
}`;
    if(t.kind==='surface') return `// A holds normalized keys and the selected controller in Q10.
// B carries feedback to the panel, isolated from the performance path.
for(int i=0;i<128;++i){
  int raw=i-(c.p[1]>>10);
  c.out->notes[i]=raw>=${t.low}&&raw<=${t.high}?c.a->notes[raw]:0;
  c.second->notes[i]=c.b->notes[i];
}
c.out->value=limit(c.a->value,0,127*1024);
c.second->value=0;
for(int i=${t.low};i<=${t.high};++i) if(c.a->notes[i]){c.second->value=(i+1)*1024;break;}`;
    if(key==='encoder') return `// A is a signed turn delta, B holds the switch.
if(!c.state[1]){c.state[0]=c.p[1];c.state[1]=1;}
c.state[0]=limit(c.state[0]+limit(c.a->value,-127*1024,127*1024),0,127*1024);
c.out->value=c.state[0];
c.second->value=c.b->value>0?1024:0;
for(int n=0;n<128;++n)c.out->notes[n]=n==(c.p[0]>>10)&&c.a->value?100:0;`;
    if(key==='hid') return `// Map X to a key offset and Y to velocity.
int key=limit((c.p[0]>>10)+(c.a->value>>10),0,127);
int velocity=limit((c.b->value?c.b->value:c.p[1])>>10,0,127);
for(int n=0;n<128;++n)c.out->notes[n]=n==key&&c.a->value?velocity:0;
c.out->value=velocity*1024;
c.second->value=c.a->value?1024:0;`;
    if(t.kind==='buttons') return `// A positive input value means pressed.
int key=limit(c.p[0]>>10,0,127);
for(int i=0;i<128;++i) c.out->notes[i]=i==key&&c.a->value>0?100:0;
c.out->value=c.p[1];
c.second->value=c.a->value>0?1024:0;`;
    if(t.kind==='leds') return `// Emit a level per pixel for the renderer.
int first=c.p[0]>>10, level=c.p[1]>>10;
for(int i=0;i<128;++i) c.out->notes[i]=0;
for(int i=0;i<128;++i) if(c.a->notes[i]){
  int pixel=${t.pixels===1?'0':'i-first'};
  if(pixel>=0&&pixel<${t.pixels}) c.out->notes[pixel]=(unsigned char)(c.a->notes[i]*level/100);
}`;
    if(key==='oled') return `// Render an ASCII status line for the monochrome display adapter.
int n=-1;
for(int i=0;i<128;++i) if(c.a->notes[i]) n=i;
int v=n>=0?n:limit(c.p[0]>>10,0,127);
auto text=c.out->notes;
text[0]=n>=0?'N':'V';text[1]=' ';
int rest=v, hundreds=rest>=100;
rest-=hundreds*100;
int tens=0;
while(rest>=10){rest-=10; ++tens;}
text[2]='0'+hundreds;text[3]='0'+tens;text[4]='0'+rest;text[5]=0;
c.out->value=v*1024;
// Five columns per glyph, LSB at the top. Render a row for a page-addressed OLED.
static constexpr unsigned char font[12][5]={
  {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},
  {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
  {54,73,73,73,54},{6,73,73,41,30},{127,4,8,16,127},{31,32,64,32,31}};
auto* pixels=c.second->notes;
for(int x=0;x<128;++x)pixels[x]=0;
for(int i=0;i<5;++i){
  if(i==1)continue;
  const int glyph=i?text[i]-'0':n>=0?10:11;
  for(int x=0;x<5;++x)pixels[6*i+x]=font[glyph][x];
}
for(int i=0;i<90;++i)pixels[36+i]=i*127<90*v?62:0;`;
    if(key==='midiDelay') return `auto* saved=(unsigned char*)c.state;
for(int i=0;i<128;++i){c.out->notes[i]=saved[i];saved[i]=c.a->notes[i];}`;
    if(key==='channelMux') return `// Each non-empty window enters the same stream with its own channel tag.
copyNotes(c.a,c.out);c.out->value=c.p[0];
copyNotes(c.b,c.second);c.second->value=c.p[1];`;
    if(key==='channelDemux') return `// Dispatch one tagged MIDI window, channel 1..16 in Q10.
for(int i=0;i<128;++i){
  c.out->notes[i]=c.a->value==c.p[0]?c.a->notes[i]:0;
  c.second->notes[i]=c.a->value==c.p[1]?c.a->notes[i]:0;
}
c.out->value=c.p[0];c.second->value=c.p[1];`;
    if(key==='midiMux') return `for(int i=0;i<128;++i){
  int x=c.a->notes[i],y=c.b->notes[i];
  c.out->notes[i]=(unsigned char)(x>y?x:y);
}`;
    if(key==='midiDemux') return 'copyNotes(c.a,c.out);\ncopyNotes(c.a,c.second);';
    if(key==='velocity'||key==='fixed') return `for(int i=0;i<128;++i){
  int v=c.a->notes[i];
  c.out->notes[i]=v?limit(${key==='fixed'?'c.p[0]>>10':'v*(c.p[0]>>10)/100'},1,127):0;
}`;
    if(['surface','midiIn','midiOut','tdmMidi'].includes(key)) return 'copyNotes(c.a,c.out);  // endpoint window supplied by the host';
    if(key==='audioChannel')return `// Each input has independent gain, mute and a one-block gain ramp.
int from=c.state[0],aux=c.state[1];
const int to=c.p[2]?0:c.p[0]>>10,other=c.p[3]?0:c.p[1]>>10;
if(!c.state[2]){from=to;aux=other;c.state[2]=1;}
for(int i=1;i<=32;++i){
  int mix=c.a->audio[i-1]*(from*32+i*(to-from))+c.b->audio[i-1]*(aux*32+i*(other-aux));
  c.out->audio[i-1]=clip(mix/3200);
}
c.state[0]=to;c.state[1]=other;`;
    if(key==='echo')return `// Circular tap at 8 kHz, averaged writes and interpolated returns.
int* line=c.state+4;
int time=limit(c.p[2]>>10,1,500)*8;
const int mix=c.p[0]>>10, feedback=c.p[1]>>10;
for(int i=0;i<32;++i){
  int x=c.a->audio[i],pos=c.state[0],phase=c.state[1];
  int tap=(pos+4096-time)&4095;
  int wet=(line[tap]*(6-phase)+line[(tap+1)&4095]*phase)/6;
  c.state[2]+=x;
  if(++phase==6){
    line[pos]=clip(c.state[2]/6+line[tap]*feedback/100);
    c.state[2]=phase=0;c.state[0]=(pos+1)&4095;
  }
  c.state[1]=phase;
  c.out->audio[i]=clip(x+(wet-x)*mix/100);
}`;
    if(key==='room')return `// Four parallel damped combs and two all-pass diffusers at 24 kHz.
static constexpr int length[6]={601,677,739,809,113,37};
int mix=c.p[0]>>10, feedback=c.p[1]>>10;
int damping=limit((c.p[2]>>10)/5,1,99);
for(int i=0;i<32;i+=2){
  int x=(c.a->audio[i]+c.a->audio[i+1])/2;
  int wet=0,base=16;
  for(int j=0;j<6;++j){
    int cursor=base+c.state[j],v=c.state[cursor];
    if(j<4){
      int& low=c.state[6+j];low+=(v-low)*(100-damping)/100;
      c.state[cursor]=clip(x+low*feedback/100);wet+=v/4;
    }else{
      int next=clip(wet+v/2);wet=v-next/2;c.state[cursor]=next;
    }
    if(++c.state[j]>=length[j])c.state[j]=0;
    base+=length[j];
  }
  for(int k=0;k<2;++k){
    int dry=c.a->audio[i+k],tap=k?wet:(c.state[10]+wet)/2;
    c.out->audio[i+k]=clip(dry+(tap-dry)*mix/100);
  }
  c.state[10]=wet;
}`;
    const effect={
      audioIn:'// Receive one PCM window.',audioOut:'// Forward to the output adapter.',tdmAudio:'// Logical TDM channel before transport.',
      blend:'int mix=c.p[0]>>10;\n  y=(x*(100-mix)+c.b->audio[i]*mix)/100;',
      fork:'c.second->audio[i]=(short)x;',
      audioDelay:'y=c.state[i]; c.state[i]=x;',
      pan:'y=x*(100-(c.p[0]>>10))/200; c.second->audio[i]=clip(x-y);',
      drive:'int mix=c.p[0]>>10, amount=c.p[1]>>10; int wet=clip(x+x*amount/12); c.state[0]+=((wet-c.state[0])*limit(256-(c.p[2]>>11),8,255))>>8; y=x+(c.state[0]-x)*mix/100;'
    };
    if(t.kind==='biquad') return `// Trapezoidal state variable filter. Coefficients change once per block.
// Interpolate tan(pi * Hz / 48000) in Q12 at 128 Hz intervals.
static constexpr short tangent[]={${table(127,i=>4096*Math.tan(Math.PI*i*128/48000))}};
int hz=limit(c.p[0]>>10,60,16000),k=hz>>7;
int g=tangent[k]+(((hz&127)*(tangent[k+1]-tangent[k]))>>7);
int damp=(1<<22)/limit(c.p[1],102,18432);
int a1=(1<<26)/(4096+((g*(g+damp))>>12));
int a2=(g*a1)>>12,a3=(g*a2)>>12;
int ic1=c.state[0],ic2=c.state[1];
for(int i=0;i<32;++i){
  int delta=c.a->audio[i]-ic2;
  int band=clip((a1*ic1+a2*delta)>>14);
  int low=clip(ic2+((a2*ic1+a3*delta)>>14));
  ic1=clip(2*band-ic1);
  ic2=clip(2*low-ic2);
  c.out->audio[i]=clip(${key==='lowpass'?'low':key==='bandpass'?'band':'c.a->audio[i]-low-((damp*band)>>12)'});
}
c.state[0]=ic1; c.state[1]=ic2;`;
    if(!Object.hasOwn(effect,key))throw Error('Missing rack kernel for '+key);
    return 'for(int i=0;i<32;++i){\n  int x=c.a->audio[i],y=x;\n  '+effect[key]+'\n  c.out->audio[i]=clip(y);\n}';
  }
  function source(key,body=kernel(key)){
    const t=RackModel.types[key];
    const name=key.split(/[^A-Za-z0-9]+/).map(s=>s.slice(0,1).toUpperCase()+s.slice(1)).join('')+'Module';
    const controls=Object.keys(t.parameters).map((k,i)=>'p['+i+'] '+k);
    return `#include "minimidi.hpp"

// ${t.name} · ${key}${t.stateWords>64?' · '+t.stateWords+' private state words':''}${controls.length?'\n// Q10 controls · '+controls.join(', '):''}
struct ${name} : minimidi::Module<${name}> {
${t.patch?.sample?'':t.patch?.kit?kitVoice(t.patch)+`  static constexpr short wave[256]={${sine}};\n`:t.kind==='generator'?`  static constexpr unsigned steps[128]={${increments}};
${t.patch.engine==='Subtractive'?'':`  static constexpr short wave[256]={${sine}};\n`}`:''}  void process(Block& c) noexcept {
    ${body.replaceAll('\n','\n    ')}
  }
};

MINIMIDI_MODULE(${name})
`;
  }
  function available(){return /^https?:$/.test(location.protocol)&&typeof Worker==='function'&&typeof DecompressionStream==='function'}
  const bytes=v=>{let b='';for(const n of v)b+=String.fromCharCode(n);return btoa(b)};
  function pack(build){
    const meta={version:1,instance:build.id,module:build.module,abi:'study-v1-q15',entry:'rack_process',
      stateBytes:4*(RackModel.types[build.module]?.stateWords||64),source:build.text,objectBase64:bytes(build.o)};
    if(expanded(build.text)!==build.text) meta.headers={'minimidi.hpp':globalThis.miniMidiHeader};
    if(build.target==='wasm32') return {format:'miniMIDI.wasm-study',...meta,target:'wasm32-unknown-unknown',
      memory:'memory',heapBase:'__heap_base',callBytes:36,windowBytes:196,wasmBase64:bytes(build.wasm)};
    return {format:'miniMIDI.arm-study',...meta,
      target:build.target==='rp2040'?'arm-none-eabi.cortex-m0plus.soft':'arm-none-eabi.cortex-m33.soft',
      address:build.address,thumbEntry:build.entry,imageBase64:bytes(build.bin)};
  }
  function start(request,notify){
    const worker=new Worker(new URL('rack-build.js?v=planner-7',document.baseURI),{type:'module'});
    worker.onmessage=e=>notify(e.data);
    worker.onerror=e=>notify({log:e.message||'Unable to start compiler.',done:true});
    worker.postMessage(request);
    return worker;
  }
  function textFor(model,j){
    return model.settings.sources.find(s=>s.id===j.id&&s.module===j.module)?.text??source(j.module);
  }
  // An accidental-mismatch check for probe results. No budgets enter the workload.
  function tag(model,plan){
    let h=0;
    for(const j of model.steps){
      const params=Object.values(plan.nodes.get(j.id).params).map(v=>Math.round(v*1024));
      for(const ch of JSON.stringify([j.id,j.on,expanded(textFor(model,j)),params]))
        h=(Math.imul(h,31)+ch.charCodeAt(0))>>>0;
    }
    return h.toString(16).padStart(8,'0');
  }
  function benchmark(model,plan){
    const steps=model.steps;
    if(steps.length>64) throw Error('This probe has room for 64 instances. Measure a smaller section.');
    const snippets=steps.map((j,i)=>{
      const params=Object.values(plan.nodes.get(j.id).params).map(v=>Math.round(v*1024));
      return `namespace instance${i} {
${textFor(model,j).replace(include,'using Window = ::minimidi::Window;\nusing Call = ::minimidi::Block;')}
static Window a{},b{},output{},other{};
static int state[${RackModel.types[j.module].stateWords||64}]{};
static Call c{&a,&b,&output,&other,{${params.join(',')}},state};
static unsigned measure(unsigned amount,unsigned step) {
  for(unsigned i=0;i<128;i++) {
    a.notes[i]=b.notes[i]=(i+step)%128<amount?88:0;
  }
  for(unsigned i=0;i<32;i++) {
    a.audio[i]=b.audio[i]=(int)((i*769+step*37)&32767)-16384;
  }
  a.value=step*1024;
  ${j.on?`const auto start=ticks();
  asm volatile("" ::: "memory");
  rack_process(c);
  asm volatile("" ::: "memory");
  return elapsed(start);`:'return 0;'}
}
}`.replace('extern "C" void rack_process','__attribute__((noinline)) static void rack_process');
    });
    return `// miniMIDI · single-processor microbenchmark for Pico SDK (USB stdio) or native host.
// A single invocation per observation. No audio, storage writes or TDM traffic.
// Time includes call and counter overhead. The probe never limits execution time.
#include <cstdio>
#define MINIMIDI_BENCHMARK
${globalThis.miniMidiHeader}
#ifdef PICO_ON_DEVICE
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "hardware/clocks.h"
#include "hardware/structs/systick.h"
static unsigned ticks(){return systick_hw->cvr;}
static unsigned elapsed(unsigned start){return (start-ticks())&0xffffff;}
#else
#include <chrono>
static unsigned ticks(){
  using namespace std::chrono;
  return (unsigned)duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
}
static unsigned elapsed(unsigned start){return ticks()-start;}
#endif
constexpr unsigned blocks=1024, jobs=${steps.length};
static unsigned measurements[blocks][jobs];
${snippets.join('\n')}
static void sweep(unsigned hz,const char* device){
  const unsigned notes[]={1,4,16,64};
  const char* stage[]={"probe_light","probe_normal","probe_dense","probe_peak"};
  for(unsigned t=0;t<blocks;t++) {
    unsigned level=notes[t/(blocks/4)];
${steps.map((j,i)=>'    measurements[t]['+i+']=instance'+i+'::measure(level,t);').join('\n')}
  }
  printf("#miniMIDI-probe,2,%s,%u,${tag(model,plan)}\\n",device,hz);
  printf("${BlockPlan.columns(model).join(',')}\\n");
  for(unsigned t=0;t<blocks;t++) {
    printf("%u,%s",t,stage[t/(blocks/4)]);
    for(auto raw:measurements[t]){
      const auto scaled=(raw*10000000000ULL+hz/2)/hz;
      printf(",%u.%04u",(unsigned)(scaled/10000),(unsigned)(scaled%10000));
    }
    printf("\\n");
  }
  printf("END\\n");
  fflush(stdout);
}
int main(){
#ifdef PICO_ON_DEVICE
  stdio_init_all();
  systick_hw->csr=0;
  systick_hw->rvr=0xffffff;
  systick_hw->cvr=0;
  systick_hw->csr=5;
  for(;;){
    while(!stdio_usb_connected()) sleep_ms(30);
    sleep_ms(350);
    sweep(clock_get_hz(clk_sys),"@PICO@");
    while(stdio_usb_connected()) sleep_ms(10);
  }
#else
  sweep(1000000000U,"host-ns");
#endif
}
`.replace('"@PICO@"','PICO_BOARD');
  }
  return {stateWords:key=>RackModel.types[key].stateWords||64,engine:t=>t.patch?.engine,source,kernel,expanded,pack,start,available,benchmark,textFor,tag,stockTag:'28606d39'};
})();
