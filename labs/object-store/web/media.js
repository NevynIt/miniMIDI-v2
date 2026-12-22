const openMedia=(()=>{
  let module;
  const ms=us=>(us/1000).toFixed(3);
  function chart(){
    const kind=+$('pattern138').value,load=selected('load138');
    const op=kind===4?'random':kind===5?'interleave':selected('cache138')?'warm':'cold';
    $('pass138').disabled=kind>3;
    const run=data.media.readings.find(r=>r.kind===kind&&r.load===load&&r.op===op);
    const budget=(run.bytes/run.n)*1e6/288000;
    const paths=['',''];
    const y=us=>(180-180*us/40000).toFixed(2);
    run.latencies.forEach((us,i)=>{
      const x=(640*(i+.5)/run.n).toFixed(2);
      paths[Number(us>budget)]+='M'+x+' 180V'+y(us);
    });
    const plot=$('plot138');
    const bars=plot.querySelectorAll('path');
    paths.forEach((d,i)=>{bars[i].setAttribute('d',d);bars[i].style.strokeWidth=460/run.n});
    bars[2].setAttribute('d','M0 '+y(budget)+'H640');
    $('budget138').textContent=(budget/1000).toFixed(2)+' ms of audio';
    $('budget138').style.bottom=budget/400+'%';
    $('count138').textContent=run.n+' reads';
    $('detail138').innerHTML='<span>Foreground gap <b>'+ms(run.gap_us)+' ms</b></span><span>'+
      (load?'Missed deadlines <b>'+run.missed+'</b>':'Renderer <b>idle</b>')+'</span>';
    metrics('metrics138',[
      ['File rate',fmt(run.bps),'B/s'],['Median',ms(run.median_us),'ms'],
      ['95th percentile',ms(run.p95_us),'ms'],['Slowest read',ms(run.max_us),'ms']
    ]);
    const over=run.latencies.filter(x=>x>budget).length;
    $('explain138').textContent=over+' of '+run.n+' reads exceeded one refill. Including consumption, the client delivered '+fmt(run.span_bps)+' B/s.'+
      (kind===5?' This rate is shared by four cursors.':run.span_bps<288000?' Preload before playing.':'');
  }
  function simulate(){
    sound.set('media',[],'Checking the virtual volume…');
    $('kit138').disabled=true;
    try{
      if(!module){
        module=new WebAssembly.Instance(new WebAssembly.Module(decode(data.media.wasm))).exports;
        module._initialize();
      }
      const sd=selected('volume138');
      if((module.demo138(sd)>>>0)!==0xd0b8ddb6)throw Error('Tide checksum mismatch');
      const pcm=new Int16Array(module.memory.buffer,module.audio138(),153600);
      const channel=i=>Float32Array.from({length:76800},(_,j)=>pcm[j*2+i]/32768);
      $('result138').textContent=(sd?'SD':'USB')+' model · Two files verified · PCM d0b8ddb6';
      $('kit138').disabled=false;
      sound.set('media',[{name:'Tide · '+(sd?'SD':'USB')+' model',seconds:1.6,
        description:'C4 · E4 · G4 · C5 from the saved 24-bit sample',
        render:()=>channel(0),right:()=>channel(1)}]);
    }catch(error){
      $('result138').textContent='The virtual save failed. No sample is available.';
      sound.set('media',[],'The virtual save failed.');
      console.error(error);
    }
  }
  $('kit138').onclick=()=>{
    const pos=module.fixture138(), ram=module.memory.buffer;
    save('miniMIDI-Tide.zip',archive([
      {name:'TIDE.WAV',out:new Uint8Array(ram,pos,1573376),crc:0x1b8b55ca},
      {name:'Tide.dspreset',out:new Uint8Array(ram,pos+1573376,180),crc:0x21098d6d}
    ],'Tide'),'application/zip');
  };
  $('logs138').onclick=$('export138').onclick=()=>save('miniMIDI-R138-evidence.zip',decode(data.media.zip),'application/zip');
  $('pattern138').onchange=chart;
  choices('cache138',[[0,'First read'],[1,'Rewind']],0,chart);
  choices('load138',[[0,'Idle'],[1,'Render']],1,chart);
  choices('volume138',[[1,'SD · FAT32'],[0,'USB · FAT16']],1,simulate);
  return ()=>{chart();simulate()};
})();
