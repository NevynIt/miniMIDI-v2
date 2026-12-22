// Display captured loads only. No device API and no synthesized timings.
const openBank=(()=>{
  const raw=decode(data.bank.audio), view=new DataView(raw.buffer);
  const hit=Float32Array.from({length:raw.length/2},(_,i)=>view.getInt16(2*i,true)/32768);
  const clip={name:'NIGHT 8 · Halo',seconds:2,description:'Four C5 strikes · 48 kHz · Same sample in both banks',
    render(){
      const out=new Float32Array(96000);
      for(let i=0;i<4;i++)out.set(hit,i*24000);
      return out;
    }};
  const wave=[];
  for(let i=0;i<hit.length;i+=32){
    const block=hit.subarray(i,i+32);
    wave.push('M'+(1+i/16)+' '+(80-Math.max(...block)*270).toFixed(1)+'V'+(80-Math.min(...block)*270).toFixed(1));
  }
  $('bankWave').firstElementChild.setAttribute('d',wave.join(''));
  const ms=us=>(us/1000).toFixed(3);
  function showLoad(){
    const full=selected('bankSize'),name=full?'BANK.BIN':'HALO.BIN';
    const run=data.bank.runs.filter(r=>r.name===name)[selected('bankTake')-1];
    const detect=run.start_to_bank_us-run.preload_us;
    $('bankFile').textContent=name+' · '+fmt(run.bytes)+' bytes';
    $('bankChoice').textContent=full?'Bring all ten sounds into SRAM, including the drums and Reed.':'Keep drums and Reed in flash. Load only Halo to save 53,488 bytes of SRAM.';
    metrics('bankMetrics',[
      ['Host to ready',(run.start_to_bank_us/1e6).toFixed(3),'s'],
      ['Bank preload',ms(run.preload_us),'ms'],
      ['Reader SRAM',fmt(run.arena_struct),'B'],
      ['Worst read',ms(run.worst_us),'ms']
    ]);
    const bar=$('bankView').querySelector('.bankTrack');
    bar.firstElementChild.style.width=detect/42000+'%';
    bar.lastElementChild.style.width=run.preload_us/42000+'%';
    $('bankKey').innerHTML='<span>Discovery and checks · '+ms(detect)+' ms</span><span>Preload · '+run.reads+' reads · '+ms(run.preload_us)+' ms</span>';
  }
  choices('bankSize',[[0,'Halo only'],[1,'Full bank']],0,showLoad);
  choices('bankTake',[[1,'First'],[2,'Second']],1,showLoad);
  $('bankZip').onclick=()=>save('miniMIDI-NIGHT8-USB.zip',decode(data.bank.kit),'application/zip');
  return ()=>{showLoad();sound.set('bank',[clip])};
})();
