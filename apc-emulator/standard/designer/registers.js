// The same MM2 commands drive the virtual panel, physical APC and touch buttons.
// C++ owns the register allocation, effect state, pad mapping and LED feedback.
export const commands = {
  sound: 0x5a000000,
  insert: 0x5a010000,
  layer: 0x5a020000,
  pad: 0x5a030000,
  read: 0x5a040000,
  restore: 0x5a050000,
  chain: 0x5a060000,
}
export function registers(plan, jobs) {
  const nodes = jobs.map((j) => plan.nodes.get(j.id))
  const slots = nodes.filter((n) => n.switchable && n.kind === 'generator' && n.choices.length > 1)
  const sounds = slots[0]?.choices ?? []
  const inserts = nodes.filter(
    (n) =>
      n.switchable &&
      n.group === 'Audio' &&
      ['biquad', 'pan', 'room', 'echo', 'drive'].includes(n.kind),
  )
  if (!slots.length && !inserts.length) return null
  if (
    slots.length > 16 ||
    inserts.length > 8 ||
    sounds.length > 64 ||
    slots.some((n) => n.choices.join() !== sounds.join())
  )
    throw Error(
      'A shared performance bank supports 16 registers with the same sound choices and eight inserts.',
    )
  const enabled = inserts.reduce((a, n, i) => a | (Number(n.on) << i), 0)
  const initial = slots.map((n) => (n.on ? n.choices.indexOf(n.module) + 1 : 0))
  const layout = { sounds, inserts: inserts.map((n) => n.module), count: slots.length }
  // An empty register is zero. Program indices are one-based.
  const source = `
struct Registers{
  static constexpr int count=${slots.length},sounds=${sounds.length},effects=${inserts.length};
  int program[count+1],fx,layer,bank,full,chain;
  void reset(){*this={{${initial.join(',')}},${enabled},0,0,0,0};}
  int find(int id){
    for(int i=0;i<count;++i)if(program[i]==id)return i;
    return -1;
  }
  void choose(int id){
    full=0;
    if(id<1||id>sounds)return;
    if(!layer){
      for(int& p:program)p=0;
      program[0]=id;
    }else{
      int i=find(id);
      if(i>=0)program[i]=0;
      else if((i=find(0))>=0)program[i]=id;
      else full=1;
    }
  }
  void effect(int k){
    int bit=1<<k;
    if(chain)fx^=bit;
    else fx=fx==bit?0:bit;
  }
  // Result high byte identifies a pad caption, low byte is the APC lamp.
  // Zero delegates the gesture and feedback to the stock APC1 instrument.
  int pad(int view,int note,bool down){
    if(note>=40)return 0;
    int i=(4-note/8)*8+note%8;
    bool b=view&16;
    int mode=view&15;
    bool voices=!b||mode==1||mode==6;
    if(sounds&&voices&&i>=8&&i<24){
      int id=bank*16+i-7;
      if(id>sounds)return 0x7f00;
      if(down)choose(id);
      return (id<<8)|32|(find(id)>=0?128:0);
    }
    if(sounds&&voices&&i>=28&&i<32){
      if(count==1&&i==29)return 0x7f00;
      if(i<30){
        if(down){layer=i-28;full=0;}
        return ((81+i-28)<<8)|8|(layer==i-28?128:0);
      }
      if(sounds<=16)return 0x7f00;
      int banks=(sounds+15)/16;
      if(down)bank=(bank+(i==30?banks-1:1))%banks;
      return ((83+i-30)<<8)|36;
    }
    if((!b&&i>=32)||(b&&mode==5&&i>=8)){
      int k=i-(b?8:32);
      if(k==7&&effects>1&&effects<8){
        if(down)chain=!chain;
        return (85<<8)|36|(chain?128:0);
      }
      if(k>=effects)return 0x7f00;
      if(down)effect(k);
      return ((65+k)<<8)|56|((fx>>k&1)?128:0);
    }
    return 0;
  }
  int event(int code,int value){
    int op=(code>>16)&255, index=code&255;
    if(op==0)choose(value+1);
    if(op==1&&value<effects)effect(value);
    if(op==6)chain=value!=0;
    if(op==2){layer=count>1&&value!=0;full=0;}
    if(op==3)return pad((code>>8)&31,index,value!=0);
    if(op==5){
      if(index<count&&value<=sounds)program[index]=value;
      if(index==16)fx=value;
      if(index==17)layer=value!=0;
      if(index==18&&value<4)bank=value;
      if(index==19)fx=(fx&127)|((value&1)<<7);
    }
    if(op==4&&index<count)return program[index];
    return fx|(layer<<8)|(bank<<9)|(full<<11)|(chain<<12);
  }
};
static Registers live;
`
  return { layout, source, slots, inserts }
}
