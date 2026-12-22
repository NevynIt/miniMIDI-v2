const openMedia=(()=>{
  let module;
  const ms=us=>(us/1000).toFixed(3);
  function chart(){
    const kind=+$('pattern138').value,load=selected('load138');
    const op=kind===4?'random':kind===5?'interleave':selected('cache138')?'warm':'cold';
    $('pass138').disabled=kind>3;
    const usb=selected('drive140');
    $('board140').textContent=usb?'Alpha reads':'PiZero reads';
    $('link140').textContent=usb?'Measured USB':'Measured SD';
    const run=(usb?data.media.usb:data.media.readings).find(r=>r.kind===kind&&r.load===load&&r.op===op);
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
  // Render the pinned score on demand. Files and names come from generated Tide only.
  let scoreVM,referenceClip;
  function reference(row,name){
    let stereo;
    function channel(i){
      if(!scoreVM){
        scoreVM=new WebAssembly.Instance(new WebAssembly.Module(decode(data.media.reference))).exports;
        scoreVM._initialize();
      }
      if(!i){
        const ptr=scoreVM.reference(row.patch,row.mode,row.n,parseInt(row.expected,16));
        if(!ptr)return null;
        stereo=new Int16Array(scoreVM.memory.buffer,ptr,384000);
      }
      return Float32Array.from({length:192000},(_,j)=>stereo[2*j+i]/32768);
    }
    return {name:name+' · reference',seconds:4,
      description:'Generated score · '+row.expected+' · no drive stalls',
      render:()=>channel(0),right:()=>channel(1)};
  }
  function voiceTable(reset){
    const patch=$('patch140').selectedIndex,mode=$('mode140').selectedIndex;
    const pages=+$('pages140').value,notes=$('notes140');
    const rows=data.media.scores.filter(r=>!r.mixed&&r.patch===patch&&r.mode===mode&&r.pages===pages);
    if(reset){
      const counts=Array.from(new Set(rows.map(r=>r.n))).sort((a,b)=>a-b);
      const old=+notes.value;
      notes.replaceChildren(...counts.map(n=>new Option(mode===3?'10 keys':String(n),n)));
      if(counts.includes(old))notes.value=old;
      else if(counts.includes(2))notes.value=2;
      if(!counts.length)notes.add(new Option('No trials',''));
      notes.disabled=counts.length<2;
    }
    const n=+notes.value;
    const preset=$('patch140').selectedOptions[0].textContent.split(' · ')[0];
    const label=preset+' · '+(mode===3?'10 keys':n+(n===1?' note':' notes'));
    $('voices140').innerHTML=['sd','usb'].map((board,index)=>{
      const title=index?'Alpha USB':'PiZero SD';
      const row=rows.find(r=>r.n===n&&r.board===board);
      if(!row)return '<div><b>'+title+'</b><span>No measurement at this setting.</span></div>';
      const dots=Array.from({length:row.runs},(_,i)=>'<i class="'+(i<row.passes?'good':'')+'"></i>').join('');
      return '<div><b class="'+(row.passes===row.runs?'passed':'fails')+'">'+title+' · '+row.passes+' of '+row.runs+' passed</b>'+
        '<span class="dots" aria-hidden="true">'+dots+'</span><span>Peak voices '+row.peak+' · Beyond preload '+row.cursors+'</span>'+
        '<span>Read after attack '+fmt(row.bytes)+' B</span><span>Preload '+ms(row.preload)+' ms · Slowest refill '+ms(row.worst)+' ms</span>'+
        '<span>Starved blocks '+fmt(row.starve)+' · Late blocks '+fmt(row.late)+'</span></div>';
    }).join('');
    const mixed=data.media.scores.find(r=>r.mixed&&r.patch===patch&&r.mode===mode&&r.pages===pages&&r.n===n);
    $('traffic140').hidden=!mixed;
    $('traffic140').textContent=mixed?'With Bravo MIDI and lamps, Alpha passed '+mixed.passes+' of '+mixed.runs+' trials. Peak refill wait '+ms(mixed.worst)+' ms.':'';
    const row=rows.find(r=>r.n===n);
    referenceClip=row?reference(row,label):null;
    $('cue140').disabled=!row;
    $('cue140').textContent=row?'Select '+label+' for preview':'No trial selected';
    $('explain140').textContent=row?'Worst figures across the displayed trials. The four-second score ends with Panic. Preview checksum '+row.expected+'.':
      'Try the 128 KiB cache or a simultaneous chord. Blank settings have no recorded trials.';
    if(module)simulate();
  }
  for(const id of ['patch140','pages140','mode140','notes140']){
    $(id).onchange=()=>voiceTable(id!=='notes140');
  }
  $('cue140').onclick=()=>{
    $('listenPick').value='1';
    $('listenPick').dispatchEvent(new Event('change'));
    $('listenPick').focus();
    $('listen').scrollIntoView({block:'center'});
  };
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
        render:()=>channel(0),right:()=>channel(1)},referenceClip].filter(Boolean));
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
  $('logs138').onclick=$('export138').onclick=()=>save('miniMIDI-files-evidence.zip',decode(data.media.zip),'application/zip');
  $('pattern138').onchange=chart;
  choices('drive140',[[0,'PiZero SD'],[1,'Alpha USB']],1,chart);
  choices('cache138',[[0,'First read'],[1,'Rewind']],0,chart);
  choices('load138',[[0,'Idle'],[1,'Render']],1,chart);
  choices('volume138',[[1,'SD · FAT32'],[0,'USB · FAT16']],1,simulate);
  return ()=>{chart();voiceTable(true);if(!module)simulate()};
})();
