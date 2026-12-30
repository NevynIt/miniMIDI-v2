'use strict';
// Each entry owns a fresh rack and song. The factory collection never writes
// to the eight user locations. Slot numbers here are the printed numbers.
const examples=[
  {name:'Chapel',bpm:86,about:'Organ stops over a walking pedal bass. Hold a chord and add Reed or Choir.',
   parts:[[1,[3,4,12,10],[0,1],[7]],[2,[15],[0],[]],[3,[9],[0],[6]]],
   lines:[[1,2,[60,64,67,72,71,67,65,64,62,65,69,72,71,67,64,62]],[2,4,[36,40,41,43,38,41,43,35]],[3,4,[72,71,69,67,65,69,67,71],2]]},
  {name:'Glass',bpm:108,about:'FM bells and plucked harmonics. Compare the dry codec with the echo on USB A.',
   parts:[[1,[8,5],[0,1],[]],[2,[14],[0],[7]],[3,[15],[0],[]]],
   lines:[[1,2,[76,71,67,71,74,71,67,62,69,72,76,79,78,74,71,67]],[2,4,[64,67,66,62,60,64,62,59],1],[3,4,[40,35,38,42,36,43,38,35]]],
   audio:[[0,1,[2]]]},
  {name:'Pulse',bpm:126,about:'Short bass, muted stabs and layered drums. Open slot 10 in 32 steps to edit the kit.',
   parts:[[1,[21],[0],[4,5]],[2,[6,19],[0],[6]],[10,[28],[0],[]]],
   lines:[[1,2,[36,null,36,48,39,null,43,36,36,48,null,36,39,43,46,43]],[2,4,[63,67,70,72,67,70,75,74],2]],kit:'four'},
  {name:'Reed',bpm:102,about:'The same D in two octaves. Hold D4 over the 32 steps or compare the octave brightness.',
   parts:[[1,[4,9],[0],[7]],[2,[0],[0],[]]],
   lines:[[1,2,[62,65,69,67,74,69,65,62,60,65,64,69,67,69,72,74]],[2,4,[50,57,46,53,48,55,50,45],1]]},
  {name:'Orbit',bpm:115,about:'Two interlocking arpeggios across both slot groups. Try the second pattern on slot 9.',
   parts:[[1,[16],[0],[6]],[9,[22],[0],[7]],[11,[13,15],[0,1],[]]],
   lines:[[1,2,[60,67,74,76,67,74,76,79,62,69,74,77,69,74,77,81]],[9,2,[79,76,74,null,72,71,67,null,77,74,69,null,67,65,62,null],1],[11,4,[36,43,40,43,38,45,41,45]]]},
  {name:'Tape',bpm:92,about:'A sampler groove with mallets, soft keys and a shuffled kit. Listen to the second beat.',
   parts:[[1,[31,7],[0,1],[7]],[2,[1],[0],[4]],[3,[15],[0],[]],[10,[28],[0],[]]],
   lines:[[1,2,[72,null,75,79,null,77,75,70,72,75,null,82,79,77,null,75]],[2,4,[63,67,62,65,60,63,65,62],2],[3,4,[36,43,34,41,32,39,34,41]]],kit:'break'},
  {name:'Relay',bpm:120,about:'Slot 1 sends transposed notes on TDM 05 to Reed in slot 3 and FM bell in slot 4. Trace the delayed return on Mix 03.',
   parts:[[1,[2,68],[0,1],[0]],[2,[15],[0],[]],[3,[4],[0],[]],[4,[8],[0],[]]],
   lines:[[1,2,[48,52,55,57,59,57,55,52,45,48,52,55,57,55,52,48]],[2,4,[36,40,43,40,33,36,40,43]]],
   midi:[[1,21,[2]],[5,1,[3]],[local(0),busId(5),[]],[busId(5),2,[]],[busId(5),3,[]]],
   audio:[[16,2,[0,3]],[2,local(2),[]]]},
  {name:'Dusk',bpm:74,about:'Choir, strings and slow moving bass. Try pattern B for an answering phrase.',
   parts:[[1,[12,11,13],[0,1],[7]],[2,[13],[0],[6]],[3,[21],[0],[]],[4,[5],[0],[6]]],
   lines:[[1,4,[69,72,71,67,65,69,67,64]],[2,4,[64,64,62,62,60,60,59,59]],[3,4,[33,40,31,38,29,36,28,35]],[4,4,[81,76,79,74,77,72,76,71],2]]}
];
function makeExample(index){
  const piece=examples[index], r=initialRack(), s=emptySong(piece.bpm);
  for(const [number,layers,enabled,fx] of piece.parts){
    const slot=r.slots[number-1];
    // Move the featured timbres to the front without duplicating stops.
    slot.layers=[...new Set([...layers,...slot.layers])].slice(0,16);
    slot.enabled=[...enabled]; slot.active=[...fx];
    slot.volume=number===10?.88:number===1?.64:.52;
  }
  for(const type of ['audio','midi']){
    for(const [from,to,fx] of piece[type]||[]) r[type].push({from,to,fx:[...fx]});
  }
  for(const [number,stride,notes,delay=0] of piece.lines){
    const [a,b]=s.patterns[number-1];
    notes.forEach((n,i)=>{
      if(n===null) return;
      const pos=delay+i*stride, v=[108,70,95,78,115,74,89,84][i%8];
      a[pos]=[{n,v}];
      b[(pos+16)%32]=[{n:n+(i%4===0?12:0),v:Math.max(40,v-12)}];
    });
  }
  if(piece.kit){
    for(let bar=0;bar<2;bar++){
      s.patterns[9][bar].forEach((hits,i)=>{
        if(piece.kit==='four'?i%4===0:[0,6,10,14].includes(i%16)) hits.push({n:60,v:115});
        if(i%8===4 || (bar&&i===31)) hits.push({n:61,v:98});
        if(i%2===0 || (bar&&i%8===7)) hits.push({n:62,v:i%4?84:52});
        if(bar&&i>=28) hits.push({n:63,v:65+(i-28)*16});
      });
    }
  }
  return {rack:r,song:s};
}
