// The disk bytes come from the firmware callbacks. USB protocol assertions
// and queue pressure are separate measurements from the native test.
let drives114;
function openDrives(){
  if(!drives114){
    const api=new WebAssembly.Instance(new WebAssembly.Module(decode(data.drives))).exports;
    api._initialize();
    const lba=$('lba114');
    let unit=1,inserted=true;
    const pos=[0,0],buttons=[$('flash114'),$('card114')];
    const hex=v=>v.toString(16).padStart(2,'0').toUpperCase();
    function read(){
      const count=api.capacity(unit),index=lba.valueAsNumber;
      const ok=count&&Number.isInteger(index)&&index>=0&&index<count;
      const ptr=ok?api.sector(unit,index):0;
      $('where114').textContent=ok?'Sector '+index:'No sector';
      $('hex114').textContent=ptr?Array.from(new Uint8Array(api.memory.buffer,ptr,16),hex).join(' '):'—';
      $('sector114').textContent=!count?'No medium available.':!ptr?'Choose an integer from 0 to '+(count-1)+'.':
        unit===0?(index===0?'Launcher boot sector · FAT12':'Read from the curated flash volume.'):
        index===0?'Partition table · the test filesystem starts at sector 32.':
        index===32?'Test partition · FAT12 boot sector.':
        index<32||index>=800?'Outside the partition · still part of the card.':'Inside the test FAT12 partition.';
      if(ok)pos[unit]=index;
      $('message114').textContent=ptr?'512 bytes read. Both units reject writes.':!count?'The other drive is independent.':'Sector outside the readable range.';
    }
    function select(i){
      unit=i;
      buttons.forEach((b,j)=>b.setAttribute('aria-pressed',String(j===unit)));
      const n=api.capacity(i),noCard=i===1&&!inserted;
      for(const [j,id] of ['sizeFlash','sizeCard'].entries()){
        const size=api.capacity(j);
        $(id).textContent=size?(size/2)+' KiB':(j===1&&!inserted?'Absent':'Ejected');
      }
      $('nameCard').textContent=inserted?'SIMCARD':'No card';
      lba.disabled=!n;lba.max=String(Math.max(n-1,0));lba.value=n?pos[unit]:'';
      $('first114').disabled=$('last114').disabled=$('write114').disabled=!n;
      $('partition114').hidden=!unit;$('partition114').disabled=!n;
      $('eject114').disabled=noCard;
      $('eject114').textContent=n?'Eject disk':'Load disk';
      read();
    }
    function mount(){
      inserted=!!selected('mode114');
      api.mount(inserted?1:0);pos[0]=0;pos[1]=831;select(1);
    }
    choices('mode114',[[1,'Test card'],[0,'No card']],1,mount);
    buttons.forEach((b,i)=>b.onclick=()=>select(i));
    lba.oninput=read;
    for(const [id,at] of [['first',0],['partition',32],['last',-1]]){
      $(id+'114').onclick=()=>{lba.value=at<0?api.capacity(unit)-1:at;read()};
    }
    $('reset114').onclick=()=>{pick('mode114',1);mount()};
    $('eject114').onclick=()=>{api.eject(unit,api.capacity(unit)?0:1);select(unit)};
    $('write114').onclick=()=>{
      const protect=api.mutation(unit);
      read();
      $('message114').textContent=protect===0x072700?'Write rejected · DATA PROTECT 07/27/00. No bytes changed.':'Unexpected write status.';
    };
    $('launcherZip').onclick=()=>save('MMLAUNCH.zip',archive(data.launch.map(({name,payload,crc})=>({name,out:decode(payload),crc})),'MMLAUNCH'),'application/zip');
    metrics('results114',[['Exact sectors','1,600',''],['Stale replies blocked','5','of 5'],['Simulated stall','200','ms'],['MIDI drops','0','of 200','ok']]);
    // Night keys plays the same triangular voices at 250 ms intervals.
    sound.set('drives',[{name:'Night keys',description:'Play the eight-note phrase from the flash launcher.',seconds:2.2,render(){
      const out=new Float32Array(105600);
      [62,65,69,72,67,65,69,62].forEach((note,i)=>{
        const hz=440*2**((note-69)/12);
        for(let j=0;j<19200;j++){
          const t=j/48000,amp=t<.009?t/.009:Math.exp(-6.31*(t-.009)/.371);
          out[i*12000+j]+=.12*amp*(2/Math.PI)*Math.asin(Math.sin(2*Math.PI*hz*t));
        }
      });
      return out;
    }}]);
    drives114=api;
    mount();
  }
}
