// The desktop fault harness and this view drive the same C++ operations.
// The only durable export is an explicit ZIP download of a saved revision.
let opened;
function openSaves(){
  if(!opened) opened=initSaves().catch(error=>{
    $('outcome').textContent='The demo needs a browser with WebAssembly and gzip support.';
    $('outcome').classList.add('fail');
    console.error(error);
  });
}

async function initSaves(){
  const lab=data.saves;
  const stream=new Blob([decode(lab.card)]).stream().pipeThrough(new DecompressionStream('gzip'));
  const initial=new Uint8Array(await new Response(stream).arrayBuffer());
  const api=new WebAssembly.Instance(new WebAssembly.Module(decode(lab.wasm))).exports;
  api._initialize();
  const ram=new Uint8Array(api.memory.buffer), buf=api.buffer(), field=api.field;
  const encoder=new TextEncoder(), decoder=new TextDecoder();
  const str=ptr=>decoder.decode(ram.subarray(ptr,ram.indexOf(0,ptr)));
  const label=i=>str(api.label(i));
  function put(text,offset=0){
    const bytes=encoder.encode(text);
    if(bytes.length>=96 || text.includes('\0'))throw Error('Invalid argument');
    ram.set(bytes,buf+offset);
    ram[buf+offset+bytes.length]=0;
    return buf+offset;
  }
  function run(op,name='',arg=0){
    return str(api.act(put(op),put(name,96),arg));
  }
  function read(name){
    const len=api.member(put(name));
    if(len<0)throw Error('Missing file');
    return ram.slice(buf,buf+len);
  }
  function crc32(bytes){
    let crc=-1;
    for(const b of bytes){
      crc^=b;
      for(let j=0;j<8;j++)crc=(crc>>>1)^((crc&1)?0xedb88320:0);
    }
    return (~crc)>>>0;
  }
  $('savedZip').onclick=()=>{
    try {
      const header=read('manifest.json'), manifest=JSON.parse(decoder.decode(header));
      const files=[{name:'manifest.json',out:header,crc:crc32(header)}];
      for(const item of manifest.files){
        const out=read(item.path),crc=crc32(out);
        if(out.length!==item.bytes || crc!==parseInt(item.crc32,16))throw Error('Verification failed');
        files.push({name:item.path,out,crc});
      }
      save(manifest.name+'.zip',archive(files,manifest.name),'application/zip');
    }catch{
      message('Export stopped.','Load a verified performance from the card.',true);
    }
  };

  const rows=lab.results.interruptions;
  const sum=key=>fmt(rows.reduce((acc,row)=>acc+row[key],0));
  metrics('findings',[
    ['Cuts tested',sum('cuts'),''],['Prior state',sum('prior'),''],
    ['New state',sum('complete'),''],['Read-only mounts',sum('divergentFatCopies'),'']
  ]);
  $('summary65').textContent='Each cut left a complete old or new state. When the two file allocation tables disagreed, the demo refused further writes. These tests used disk images. Physical SD recovery is still open.';
  $('report').onclick=()=>save('R65-results.json',JSON.stringify(lab.results,null,2)+'\n','application/json');
  $('trace65').onclick=()=>save('R65-replay.jsonl',lab.replay,'application/x-ndjson');

  // R65 edits only the level and input settings. Render its verified score
  // once through the same sampler/Ember path as Restore, without touching
  // the writable image, pending confirmation, focus or name draft.
  let events65, samples65;
  function sampler(){
    if(samples65)return samples65;
    const copy=performanceEngine(initial),voice=copy.api;
    if(copy.run(0)!=='builtIn'||copy.run(1)!=='ok'||copy.run(11)!=='ok')return null;
    const [frames,count]=copy.state().meter;
    const midi=new Uint32Array(voice.memory.buffer,voice.trace(2),count*5);
    if(count!==events65.length||events65.some((row,i)=>row.some((v,j)=>midi[i*5+j]!==v)))
      return null;
    samples65=new Int16Array(voice.memory.buffer,voice.trace(0),frames).slice();
    return samples65;
  }

  function draw(events){
    events65=events;
    const tracks=['Reed','Halo','Pocket'];
    const colors=['#7bdfb8','#ffa47e','#e5dc85'];
    const notes=tracks.map(()=>[]), active=new Map();
    for(const [frame,track,status,key,velocity] of events){
      const id=track*128+key;
      if((status&240)===144 && velocity)active.set(id,{frame,velocity});
      else if(((status&240)===128 || (status&240)===144) && active.has(id)){
        const start=active.get(id);
        notes[track].push([start.frame,frame,key,start.velocity]);
        active.delete(id);
      }
    }
    $('roll').innerHTML='<div class="bars">'+Array.from({length:8},(_,i)=>'<span>0'+(i+1)+'</span>').join('')+'</div>'+
      notes.map((row,i)=>{
        const pitch=[...new Set(row.map(n=>n[2]))].sort((a,b)=>b-a);
        return '<span>'+tracks[i]+'</span><svg aria-hidden="true" viewBox="0 0 1024 48" preserveAspectRatio="none" style="color:'+colors[i]+'">'+
          row.map(([on,off,key,velocity])=>{
            const y=4+pitch.indexOf(key)*35/Math.max(1,pitch.length-1);
            return '<rect x="'+(on/720)+'" y="'+y+'" width="'+Math.max(4,(off-on)/720-2)+'" height="5" rx="1.5" opacity="'+(.6+velocity/320)+'"/>';
          }).join('')+'</svg>';
      }).join('');
  }

  function message(title,explanation,warn=false){
    const el=$('outcome'), heading=document.createElement('strong');
    heading.textContent=title;
    el.replaceChildren(heading,' '+explanation);
    el.classList.toggle('fail',warn);
  }
  const problem={
    missing:'Insert the original card, then preview again.',
    stale:'The card or revision changed. Check the saved copy before retrying.',
    name:'Choose 1–24 uppercase letters, digits or spaces. Avoid reserved names and outer spaces.',
    full:'The virtual card is full. Load a saved performance to replace or reset the demo.',
    invalid:'The saved files did not pass verification.',
    readOnly:'The two file allocation tables disagree. This card is read-only.',
    failed:'The file copy stopped before commit. Your edits are still in memory.',
    uncertain:'The write was interrupted. Check the revision on the card before retrying. Your edits are still in memory.'
  };
  function error(code){
    message(code==='uncertain'?'Check the card.':'No save.',problem[code]||'Preview again to continue.',true);
  }
  const prompt=$('decision');
  let action=null;
  function ask(title,text,button,fn){
    $('question').textContent=title;
    $('detail').textContent=text;
    $('accept').textContent=button;
    action=fn;
    sound.stop();
    prompt.showModal();
  }
  $('decline').onclick=()=>prompt.close();
  prompt.onclose=()=>{action=null;run('cancel')};
  $('accept').onclick=()=>{
    const fn=action;
    action=null;
    prompt.close();
    if(fn)fn();
  };

  function update(){
    const current=label(-2), boot=label(-1), mounted=field(1), dirty=field(7);
    const level=field(3);
    sound.set('saves',current&&level?[{
      name:'NIGHT 8',seconds:15.36,description:'Reed, Halo and Pocket · Ember · '+level+'% mix',
      render:()=>{
        const pcm=sampler();
        return pcm&&Float32Array.from(pcm,x=>Math.trunc(x*level/100)/32768);
      }
    }]:[],current?'Raise the mix level above 0% to listen.':'Load a saved performance to listen.');
    $('workName').textContent=current||'Built-in';
    $('workName').classList.toggle('long',current.length>12);
    $('editState').textContent=dirty?'Unsaved':current?'Revision '+field(2):'Ready';
    $('editState').classList.toggle('warn',!!dirty);
    $('songDetails').textContent=current?'8 bars · 125 BPM · Ember insert':'No performance loaded. Choose Load to open a song.';
    $('roll').hidden=!current;
    $('bootLabel').textContent='Boot · '+(boot||'Built-in');
    $('eject').textContent=mounted?'Remove card':'Insert card';
    $('faultLabel').textContent=mounted&&!field(15)?'Card read-only':'Next save';
    $('reboot').disabled=$('eject').disabled=false;
    $('savedZip').disabled=!(current && mounted);
    for(const el of ['level','trigger','monitor','routing','saveName','saveFault','preview'])$(el).disabled=!current;
    $('level').value=field(3); range($('level'));
    $('gain').textContent=field(3)+'%';
    $('trigger').selectedIndex=field(4);
    $('monitor').selectedIndex=field(5);
    $('routing').selectedIndex=field(6);
    $('catalog').replaceChildren();
    if(!mounted)$('catalog').innerHTML='<p>Card removed. Edits stay in memory until restart.</p>';
    for(let i=0;i<field(0);i++){
      const name=label(i), entry=document.createElement('div'), revision=field(20+i);
      entry.className='entry';
      entry.innerHTML=icon('file')+'<div><strong></strong><small>Revision '+revision+' · 18 files</small></div>'+
        '<button class="border">Load</button><button class="border">Use at boot</button>';
      entry.querySelector('strong').textContent=name;
      const [loadBtn,bootBtn]=entry.querySelectorAll('button');
      loadBtn.setAttribute('aria-label','Load '+name);
      loadBtn.onclick=()=>{
        if(dirty)ask('Discard unsaved edits?','Load '+name+' from the virtual card.','Discard and load',()=>load(name));
        else load(name);
      };
      bootBtn.setAttribute('aria-label','Use '+name+' at boot');
      if(boot===name){
        bootBtn.textContent='Boot choice';
        bootBtn.classList.add('marked');
        bootBtn.disabled=true;
      }
      bootBtn.onclick=()=>{
        const result=run('boot',name);
        update();
        if(result!=='ok')return error(result);
        message('Boot choice saved.',name+' will load on restart. The current performance is unchanged.');
      };
      $('catalog').append(entry);
    }
  }
  function load(name){
    const result=run('load',name,1);
    if(result!=='ok')return error(result);
    $('saveName').value=name;
    update();
    message('Loaded '+name+'.','Stopped and unarmed. The boot choice is unchanged.');
  }
  function edit(){
    run('edit','',+$('level').value | $('trigger').selectedIndex<<8 | $('monitor').selectedIndex<<16 | $('routing').selectedIndex<<24);
    update();
    message(field(7)?'Unsaved edits.':'No changes.', 'The card still holds revision '+field(2)+'. Preview a name to save.');
  }
  $('monitor').innerHTML=$('routing').innerHTML=['All musical','Computer','APC keys','Aux'].map(s=>'<option>'+s+'</option>').join('');
  $('level').oninput=$('trigger').onchange=$('monitor').onchange=$('routing').onchange=edit;
  $('preview').onclick=()=>{
    const name=$('saveName').value;
    if(!/^[A-Z0-9 ]{1,24}$/.test(name))return error('name');
    const status=run('preview',name);
    if(!['new','replace'].includes(status))return error(status);
    const replace=status==='replace', revision=field(11);
    const fault=+$('saveFault').value;
    const desc=replace?'Replace revision '+revision+' with revision '+(revision+1)+'?':'Save all 18 files as a new performance?';
    const boot=name===label(-1)?' This name is already selected for boot.':' Boot choice stays unchanged.';
    const warning=fault?' Fault selected for this write — '+$('saveFault').selectedOptions[0].textContent+'.':'';
    ask((replace?'Replace ':'Save ')+name+'?',desc+boot+warning,replace?'Confirm replace':'Confirm save',()=>{
      const result=run(replace?'replace':'save','',fault);
      $('saveFault').value=0;
      update();
      if(result!=='ok')return error(field(15)?result:'readOnly');
      message('Saved '+name+'.','Revision '+field(2)+' verified. All 18 files reopened.'+boot);
    });
  };
  $('eject').onclick=()=>{
    if(field(1)){
      run('eject');
      message('Card removed.','Restart to try the built-in set, or insert the card to keep editing.');
    }else{
      run('insert','',1);
      message('Card available.','Choose Load to recall a performance. Insertion never changes the working copy.');
    }
    update();
  };
  function reboot(){
    const result=run('restart');
    update();
    if(result==='ok'){
      $('saveName').value=label(-2);
      message('Recalled '+label(-2)+'.','The song is stopped and recording is unarmed.');
    }else message('Built-in ready.',result==='missing'?'Insert a card to browse saved songs.':'Choose Load to open a performance.');
  }
  $('reboot').onclick=()=>field(7)?ask('Restart without saving?','Your unsaved edits will be lost. The virtual card stays intact.','Discard and restart',reboot):reboot();
  function reset(){
    ram.set(initial,api.image());
    run('start','',1);
    load('NIGHT 8');
    draw(JSON.parse(decoder.decode(read('events.json'))));
    $('saveName').value='JAZZ 90';
    $('saveFault').value=0;
    update();
    message('NIGHT 8 is open.', 'Preview JAZZ 90 to save a copy. Then choose which performance to load at boot.');
  }
  $('startOver').onclick=()=>ask('Reset this demo?','This discards the virtual card and restores the original NIGHT 8.','Reset demo',reset);
  reset();
}
