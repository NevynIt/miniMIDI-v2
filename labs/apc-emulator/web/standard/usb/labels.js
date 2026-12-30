const functions=['MIDI in','MIDI out','MIDI FX','Audio in','Audio out','Audio FX','Voices','TDM'];
const buses=['Main','Bus 2','Bus 3','Bus 4','Bus 5','Bus 6','Bus 7','Bus 8'];
const banksHere=['Flash','Bank 2','Bank 3'];
const names=[...programs,...range(8).map(i=>'MIDI '+(i+1))];
export const views=['Play A','Play B','Assign','Steps','MIDI','Audio','Files','System'];
export const address=i=>(4-(i>>3))*8+i%8;
export function describe(m){
 const [page,b,mode,slot,half,poly,bank,target,src,pattern,beat,focus,monitor]=m.slice(40,53);
 const bpm=m[53]+256*m[54],preset=m[59],picker=m[55];
 const row=range(8).map(i=>'Slot '+padNumber(8*half+i));
 const layers=range(16).map(i=>names[m[96+i]]||'Empty');
 const fx=range(8).map(i=>(i<4?midiFx:audioFx)[m[112+i]]);
 const active=layers.filter((v,i)=>v!=='Empty'&&m[94+(i>>3)]&(1<<(i&7)));
 const limits=range(8).map(i=>(i+1)+' note'+(i?'s':''));
 const slots=range(16).map(i=>'Slot '+padNumber(i));
 const destinations=range(8).map(i=>'Out '+(i+1));
 const allFx=[...midiFx,...audioFx];
 let labels=[],hint='',scenes=['Slots','Prev','Next','Back',''];
 if(!page){
   scenes[3]=b?'View A':'View B';
   labels=[...row,...layers,...limits,...fx];
   hint='Select a slot. Layer registers with rows 2–3, set polyphony on row 4 and switch inserts on row 5.';
   if(b){
     let middle=[...layers,...limits];
     hint=functions[mode]+' · The bottom row selects a function. Toggle registers and set the note limit above it.';
     if(mode===0||mode===3||mode===4){
       middle=[...(mode===0?midiSources:buses),...fx,'Link','Listen','Mute','No FX','Follow','Steps','TDM','View A'];
       hint=functions[mode]+' · Choose a port on row 2 and press Link. Row 3 switches the slot inserts.';
     }
     if(mode===2||mode===5){
       const offset=mode===2?0:4;
       middle=[...fx.slice(offset,offset+4),'Edit 1','Edit 2','Edit 3','Edit 4',...allFx.slice(offset,offset+8),
         'Move ←','Move →','Bypass','Reset','Vol −12','Vol −1','Vol +1','Vol +12'];
       hint=functions[mode]+' · Editing insert '+(focus+1)+'. Select a preset on row 3. Move it in the chain on row 4.';
     }
     if(mode===7){
       middle=['M TX','M RX','A TX','A RX','1–16','17–32','','',...range(16).map(i=>'Ch '+padNumber(m[57]*16+i))];
       hint='TDM · Choose MIDI or audio, TX or RX, then a channel. Each channel accepts one writer. Local routing only.';
     }
     labels=[...row,...middle,...functions];
   }
 }else if(page===1){
   if(!target){labels=[...row,...layers,...fx,...banksHere];hint='Select a register or insert to replace. Use the bottom row to switch program banks.'}
   else{
     scenes[4]='Clear';
     labels=target<=16?[...range(32).map(i=>names[bank===0?i:bank===1?i+32:i+32*(i&1)]),...destinations]:
       [...(target<=20?midiFx:audioFx),...Array(24).fill(''),'Bypass',...Array(6).fill(''),'Back'];
     hint=(target<=16?'Register '+target:'Insert '+(target-16))+' · Choose a replacement or press Back.';
   }
 }else if(page===2){
   scenes=range(5).map(i=>'Pat '+String.fromCharCode(i+65));
   labels=[...row,...range(32).map(i=>padNumber(i))];
   const title='Pattern '+String.fromCharCode(65+pattern);
   hint=title+' · Tap a step to write or clear it. Hold keys to enter a chord. Press Steps again for the overview.';
   if(m[72]){
     scenes=[...range(4).map(i=>'Beat '+(1+i+(m[73]&4))),'32 steps'];
     labels=[...range(32).map(i=>padNumber(half*8+i%8)+' · '+padNumber(m[73]*4+(i>>3))),...range(8).map(i=>'Beat '+(i+1))];
     hint=title+' · Beat '+(m[73]+1)+'. One slot per column. Steps run down the rows. Press Steps again for all 32 steps.';
   }
 }else if(page===3){
   scenes[3]='Follow';
   labels=[...midiSources,...slots,...destinations,...fx];
   hint=midiSources[src]+' · Select a source, then toggle slots or MIDI through channels. Follow is '+(m[61]?'on.':'off.');
 }else if(page===4){
   labels=[...slots,...buses.map((_,i)=>'Ret '+(i+1)),...buses,...fx];
   hint='Choose a slot, then toggle returns, output buses and inserts. Listening to '+buses[monitor]+'.';
 }else if(page===5){
   scenes[4]='Apply';
   const rows=preset?['Set A','Set B','Rack','Song']:['Rack ↓','Rack ↑','Song ↓','Song ↑'];
   labels=[...rows.flatMap(row=>range(8).map(i=>row+'\n'+(i+1))),...banksHere,preset?'Files':'Sets','','','Back','Apply'];
   hint=(m[58]?rows[(m[58]-1)>>3]+' '+((m[58]-1)%8+1)+' · Press Apply to confirm.':preset?'Choose a set, a rack or a song, then Apply.':'↓ Load or ↑ save in session RAM. Choose a location and Apply. Banks switch immediately.');
 }else{
   labels=[...buses,...range(8).map(i=>(60+i*20)+' bpm'),...range(16).map(i=>'Mute '+(i+1)),'Follow','A / B','','','','','','Panic'];
   hint='Monitor one output bus. Row 2 sets tempo. Rows 3 and 4 mute individual slots.';
 }
 if(picker){labels=pages;hint='Choose a page with the top row or press Shift again.'}
 const notice=['','This step already has four notes.','Channel in use. Choose a free channel.','Empty memory.','Song memory holds up to 128 events. Previous save kept.','Applied.','All 48 voices are in use.'];
 return {slot,poly,beat,monitor,active,labels,hint:notice[m[60]]||hint,bpm,view:page?page+1:b,controls:{
   scenes,tracks:[...pages.slice(0,6),'1–8','9–16'],knobs:range(8).map(i=>i===7&&page===2?bpm+' BPM':padNumber(half*8+i)+' · '+Math.round(100*m[120+i]/127)+'%')
 }};
}
