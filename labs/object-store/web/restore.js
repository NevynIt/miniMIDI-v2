// The same C++ storage service, sequencer and synth as the file-backed rehearsal.
let restoreTask;
function openRestore(){
  if(!restoreTask)restoreTask=initRestore().catch(error=>{
    $('message91').textContent='Unable to open the private copy. Check WebAssembly and gzip support.';
    $('message91').classList.add('warn');
    console.error(error);
  });
}

async function initRestore(){
  const lab=data.restore, report=lab.results;
  const stream=new Blob([decode(lab.card)]).stream().pipeThrough(new DecompressionStream('gzip'));
  const initial=new Uint8Array(await new Response(stream).arrayBuffer());
  const {api,mem,state,run}=performanceEngine();
  const names=['Reed','Halo','Pocket'];
  const lanes=names.map((_,i)=>$('lane'+i+'91'));
  const share=$('share91'), allowShared=0x1000;
  let full=false,damage=0,map=[0,1,2],source,active,previous,confirm=false;
  const tell=(text,warn=false)=>{
    $('message91').textContent=text;
    $('message91').classList.toggle('warn',warn);
  };
  const error={
    song:'The score failed its integrity check. Repair the song before either restore.',
    assets:'The snapshot is incomplete. Check Chime.wav or restore just the song.',
    unbound:'Assign a destination to each track.',
    collision:'Tracks share a destination. Turn on “Allow shared destinations” or choose different channels.',
    stale:'The working copy changed. Preview the restore again.',
    noTarget:'Load DAYBREAK to map the tracks onto Soft Keys.',
    invalid:'Could not verify every required file. The previous choice is unchanged.',
    noSnapshot:'Take a snapshot first.', busy:'Stop and disarm the transport before applying.',
    readOnly:'The FAT copies disagree. This card is read-only.',preview:'Preview before applying.'
  };
  function render(){
    if(run(11)!=='ok')return null;
    const {rig,meter}=state();
    const [frames,count]=meter;
    const pcm=new Int16Array(api.memory.buffer,api.trace(1),frames);
    const peaks=[];
    for(let i=0;i<160;i++){
      let peak=0;
      for(let j=Math.floor(i*frames/160);j<Math.floor((i+1)*frames/160);j++)peak=Math.max(peak,Math.abs(pcm[j]));
      peaks.push(peak);
    }
    const events=new Uint32Array(api.memory.buffer,api.trace(2),count*5).slice();
    return {rig,meter,peaks,events,pcm:pcm.slice()};
  }
  function chart(id,take){
    if(!take){$(id).textContent='No complete render';return;}
    const points=take.peaks.map((v,i)=>{
      const h=Math.max(.6,v*19/take.meter[3]);
      return 'M'+(2+i*4)+' '+(21-h)+'v'+(h*2);
    }).join('');
    $(id).innerHTML='<span>'+take.rig.instrument+'</span><svg role="img" aria-label="'+
      take.rig.song.title+' peak envelope" viewBox="0 0 640 42" preserveAspectRatio="none"><path d="'+
      points+'"/></svg><span title="Peak sample magnitude">'+fmt(take.meter[3])+'</span>';
  }
  function drawScore(){
    const notes=[[],[],[]],held=new Map();
    const {events,meter}=source;
    for(let i=0;i<events.length;i+=5){
      const [at,track,status,key,vel]=events.subarray(i,i+5),id=track*128+key;
      if(status>>4===9&&vel)held.set(id,[at,vel]);
      else if((status>>4===8||status>>4===9)&&held.has(id)){
        const [start,velocity]=held.get(id);
        notes[track].push({start,end:at,velocity,key});
        held.delete(id);
      }
    }
    $('lanes91').innerHTML='<div class="bars">'+Array.from({length:8},(_,i)=>'<span>0'+(i+1)+'</span>').join('')+'</div>'+
      notes.map((row,i)=>{
        const keys=row.map(n=>n.key),lo=Math.min(...keys),span=Math.max(1,Math.max(...keys)-lo);
        const color='var(--lane'+i+')';
        return '<span style="color:'+color+'">'+names[i]+'</span><svg style="color:'+color+'" viewBox="0 0 640 44" preserveAspectRatio="none">'+
          row.map(n=>'<rect x="'+(640*n.start/meter[0])+'" y="'+(36-(n.key-lo)*33/span)+'" width="'+
          Math.max(2,640*(n.end-n.start)/meter[0]-1)+'" height="5" rx="1.5" opacity="'+(.52+n.velocity/270)+'"/>').join('')+'</svg>';
      }).join('');
    $('count91').textContent=meter[1]+' events · '+meter[2]+' notes';
    chart('before91',source);
  }
  const fields=[
    ['Song',r=>r.song.title+' · '+(r.song.title==='Night 8'?'8 bars':'2 bars')],
    ['Synth',r=>r.instrument],
    ['Track → Ch',r=>r.song.binding.map(i=>r.channels[i]).join(' / ')+' · '+r.output],
    ['Controls',r=>'CC '+r.controls.join(' / ')],
    ['Insert & level',r=>r.effect+' · '+r.level+'%'],
    ['Monitor / Rec',r=>r.monitor+' / '+r.record],
    ['Record start',r=>r.start==='firstNote'?'First note':'Play']
  ];
  function compare(s){
    const from=s.next?s.rig:previous||s.rig,to=s.next||s.rig;
    $('from91').textContent=s.next?'Working copy':previous?'Before':'Working copy';
    $('to91').textContent=s.next?'After apply':previous?'Applied':'No preview';
    $('diff91').innerHTML=fields.map(([label,read])=>{
      const a=from?read(from):'—',b=(s.next||previous)&&to?read(to):'—';
      return '<tr><th scope="row">'+label+'</th><td>'+a+'</td><td'+(a!==b&&b!=='—'?' class="changed"':'')+'>'+b+'</td></tr>';
    }).join('');
    chart('after91',active);
    $('meter91').textContent=active?'Working copy · '+active.rig.song.title+' · '+active.meter[1]+
      ' events · '+active.meter[2]+' notes · '+active.meter[6]+' fallbacks':'Working copy unavailable. Load a verified performance.';
  }
  function proposedClip(next,whole){
    return {name:'After apply',description:next.song.title+' · '+next.instrument+' · Unsaved preview',
      seconds:report.trials.yesterday.meter[0]/48000,render:()=>{
        // Recreate the plan on an isolated copy. The fixed DAYBREAK destination
        // has the same non-song state for every permitted selective restore.
        const copy=performanceEngine(mem.subarray(api.image(),api.image()+initial.length));
        copy.run(0);
        const [a,b,c]=next.song.binding;
        const lanes=allowShared|a|(b<<4)|(c<<8);
        if(copy.run(3)!=='ok'||copy.run(whole?5:4,lanes)!=='ready'||copy.run(6)!=='ok'||
           JSON.stringify(copy.state().rig)!==JSON.stringify(next)||copy.run(11)!=='ok')return null;
        const pcm=new Int16Array(copy.api.memory.buffer,copy.api.trace(1),copy.state().meter[0]);
        return Float32Array.from(pcm,x=>x/32768);
      }};
  }
  function show(){
    const s=state(),captured=!!s.snapshot;
    $('source91').textContent=captured?'JAZZ 90':'Working performance';
    $('seal91').textContent=captured?(damage?'Damaged':'Snapshot'):'Unsaved';
    $('seal91').classList.toggle('warn',!captured||!!damage);
    $('size91').textContent=captured?'19 files · '+fmt(report.snapshotBytes)+' B at capture':'Ready to capture';
    $('dirty91').textContent=(s.source||'Built-in')+(s.dirty?' · Edited':' · Stopped');
    $('dirty91').classList.toggle('warn',!!s.dirty);
    $('song91').setAttribute('aria-pressed',String(!full));
    $('full91').setAttribute('aria-pressed',String(full));
    $('song91').disabled=$('full91').disabled=!captured;
    $('shareLabel91').hidden=full||!captured;
    lanes.forEach((select,i)=>{
      const channels=full?source.rig.channels:report.trials.daybreak.rig.channels;
      select.replaceChildren(...channels.map((ch,k)=>new Option((full?names[k]:'Soft Keys')+' · Ch '+ch,String(k))));
      if(!full)select.add(new Option('Unassigned','15'));
      select.value=String(full?i:map[i]);
      select.disabled=full||!captured;
    });
    $('needs91').textContent=!captured?'Save the whole rig as JAZZ 90, then open DAYBREAK on Soft Keys.':
      full?'19 files · Sampler, original routing, controls and Ember.':
      '1 file · song.sqc ('+fmt(report.scoreBytes)+' B). Keep the synth, controls, effects and output.';
    $('accept91').textContent=!captured?'Take snapshot':!s.plan?'Preview':full?'Apply full rig':'Apply song';
    $('accept91').disabled=false;
    $('cancel91').disabled=!s.plan;
    $('fault91').disabled=!captured;
    $('save91').disabled=!s.dirty||!captured||!!s.plan;
    $('save91').textContent=s.mix?(confirm?'Confirm replace':'Replace REMIX'):'Save as REMIX';
    $('load91').disabled=!s.mix;
    $('write91').textContent=fmt(s.writes)+' writes';
    $('saved91').textContent=s.mix?'REMIX · version '+s.mix+' on card':'No REMIX saved yet.';
    $('current91').textContent='Boot · '+(s.boot||'Built-in');
    $('boot91').options[1].disabled=!s.mix;
    $('boot91').options[2].disabled=!captured;
    $('choose91').disabled=$('boot91').disabled=$('today91').disabled=$('restart91').disabled=!captured;
    compare(s);
    const clips=[];
    if(active)clips.push(pcmClip('Working copy',active.rig.song.title+' · '+active.rig.instrument+' · '+active.rig.effect,active.pcm));
    if(captured&&source)clips.push(pcmClip('Snapshot at capture','Night 8 · R46 sampler · Ember',source.pcm));
    if(s.plan)clips.push(proposedClip(s.next,full));
    sound.set('restore',clips,'Load a verified performance to listen.');
  }

  function preview(intro=''){
    confirm=false;previous=null;
    const binding=map[0]|(map[1]<<4)|(map[2]<<8);
    const status=full?run(5):run(4,binding|(share.checked?allowShared:0));
    show();
    if(status==='ready'){
      if(full)return tell(intro+'All 19 files verified. Applying will replace the whole working rig.');
      const shared=map.find((lane,i)=>map.indexOf(lane)!==i);
      const group=names.filter((_,i)=>map[i]===shared);
      const detail=shared===undefined?'The player will translate 106 program changes for Soft Keys.':
        (group.length===3?'All three tracks':group.join(' and '))+' will share Soft Keys on Ch '+state().next.channels[shared]+'.';
      tell(intro+'Score verified. '+detail+(damage===1?' Chime is unnecessary for this restore.':''));
    }else tell(error[status]||status,true);
  }
  function capture(){
    const status=run(2);
    if(status!=='ok'){tell(error[status]||status,true);return;}
    active=render();
    preview('Saved JAZZ 90 and opened DAYBREAK. ');
  }
  function reset(automatic){
    damage=0;map=[0,1,2];full=confirm=false;previous=null;
    share.checked=false;
    $('fault91').value=$('boot91').value='0';
    mem.set(initial,api.image());
    if(run(0)!=='ok'||run(1)!=='ok')throw Error('Fixture unavailable');
    source=active=render();
    drawScore();
    if(automatic)capture();
    else{
      show();
      tell('NIGHT 8 is open with R65’s edits. Take a snapshot to save all 19 files on a fresh virtual card.');
    }
  }
  function reload(op,reason=''){
    confirm=false;previous=null;
    const result=run(op);
    active=render();
    if(result==='ok'&&active?.rig.instrument==='Soft Keys'){
      full=false;
      map=active.rig.song.binding.slice();
      share.checked=new Set(map).size<map.length;
    }
    show();
    const s=state();
    tell(reason+(result==='ok'?s.source+' loaded. Stopped and disarmed.':error[result]||result),result!=='ok'||!!reason);
  }
  $('reset91').onclick=()=>reset(false);
  $('full91').onclick=()=>{full=true;preview()};
  $('song91').onclick=()=>{full=false;preview()};
  share.onchange=()=>preview();
  lanes.forEach((sel,i)=>sel.onchange=()=>{map[i]=+sel.value;preview()});
  $('cancel91').onclick=()=>{
    run(7);show();tell('Preview cancelled. The working performance, virtual card and boot choice are unchanged.');
  };
  $('accept91').onclick=()=>{
    const s=state();
    if(!s.snapshot)return capture();
    if(!s.plan)return preview();
    const status=run(6);
    if(status==='ok'){
      previous=s.rig;active=render();
      tell((full?'Full rig restored.':'Song restored on Soft Keys.')+' Only the working copy changed. Boot remains '+s.boot+'.');
    }else tell(error[status]||status,true);
    show();
  };
  $('fault91').onchange=()=>{
    confirm=false;
    const n=+$('fault91').value,change=n<=2?n:0;
    if(damage!==change){
      if(damage)run(12,damage===1?0:damage);
      if(change)run(12,change);
      damage=change;
      active=render();
    }
    if(n>10){
      show();
      tell('The next REMIX save will be interrupted. Apply a restore first if the working copy is clean.',true);
    }else preview();
  };
  $('today91').onclick=()=>{reload(3);preview('DAYBREAK reopened. ')};
  $('restart91').onclick=()=>reload(0);
  $('load91').onclick=()=>reload(10);
  $('save91').onclick=()=>{
    const s=state();
    if(s.mix&&!confirm){
      confirm=true;show();tell('Replace REMIX version '+s.mix+'? Press Confirm replace to continue.',true);return;
    }
    confirm=false;
    const n=+$('fault91').value;
    if(n>10)run(13,n-10);
    const result=run(8,s.mix?1:0);
    run(13,0);
    if(n>10){
      $('fault91').value='0';
      reload(0,'Interrupted save ('+result+'). ');
      const after=state();
      tell('Save returned '+result+'. Restart loaded '+(after.source||'the built-in fallback')+'. '+
        (after.mix>s.mix?'The complete REMIX survived as version '+after.mix+'.':
        after.mix?'Previous REMIX version '+after.mix+' survived.':'No partial REMIX was published.'),true);
      return;
    }
    show();
    tell(result==='ok'?'Saved REMIX version '+state().mix+'. Boot remains '+state().boot+'.':error[result]||result,result!=='ok');
  };
  $('choose91').onclick=()=>{
    confirm=false;
    const result=run(9,+$('boot91').value);
    show();
    tell(result==='ok'?'Next boot will load '+state().boot+'. The working copy is unchanged.':error[result]||result,result!=='ok');
  };
  $('report91').onclick=()=>save('miniMIDI-R91.json',JSON.stringify({session:state(),rehearsal:report},null,2),'application/json');
  window.addEventListener('hashchange',()=>{
    if(location.hash!=='#restore'&&(state().plan||confirm)){
      confirm=false;
      run(7);
      show();
      tell('Left Restore. Pending confirmation cancelled. The working copy is unchanged.');
    }
  });
  reset(true);
  $('report91').disabled=false;
}
