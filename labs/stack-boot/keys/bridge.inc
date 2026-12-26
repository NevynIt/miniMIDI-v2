// Forward original USB-MIDI packets exactly once, before local cable folding.
// Pick at most two destinations. Prefer the non-APC instrument, and keep the
// panel on cable 1. Never route a transmitted packet back through the parser.
struct MidiPath { Byte idx=255, cable=0; };
static MidiPath paths[2];
static void findOutputs(Ports &io) {
  paths[0]={};paths[1]={};
  MidiPath apc{},panel{};
  for(auto &node:io.devices.hub.nodes){
    if(!node.epoch || !mounted[node.address])continue;
    bool surface=node.vid==0x09e8 && node.pid==0x004e;
    for(unsigned j=0;j<node.count;j++){
      auto &opt=node.options[j];
      if(opt.kind!=Kind::MidiOut && opt.kind!=Kind::Panel)continue;
      unsigned idx=tuh_midi_itf_get_index(node.address,opt.itf);
      if(idx>=CFG_TUH_MIDI || !tuh_midi_mounted(idx))continue;
      MidiPath path{Byte(idx),opt.cable};
      if(surface){if(opt.cable==0)apc=path;else if(opt.cable==1)panel=path;}
      else if(paths[0].idx==255)paths[0]=path;
      else if(paths[1].idx==255)paths[1]=path;
    }
  }
  if(paths[0].idx==255)paths[0]=apc;
  if(panel.idx!=255)paths[1]=panel;
  io.destinations=(paths[0].idx!=255)+2*(paths[1].idx!=255);
}
static void bridgeOut(Ports &io,const Byte *data){
  auto dst=paths[data[0]>>4];
  if(dst.idx==255)return;
  Byte packet[4]={Byte((dst.cable<<4)|(data[0]&15)),data[1],data[2],data[3]};
  if(tuh_midi_packet_write(dst.idx,packet))++io.toHub;
  else ++io.bridgeDropped;
}
