let selected=[],serial=0;
const statusText=message=>$('result').textContent=message;
async function choose(files,zip){
 const token=++serial;
 selected=[];
 $('files').replaceChildren();$('load').disabled=true;
 $('progress').hidden=true;
 $('archiveInfo').textContent='';
 try{
  if(!files.length){statusText('No input selected.');return}
  if(files.length>2048)throw Error('Over 2,048 entries. Choose one session');
  const rows=[];
  if(zip){
   if(files.length>2||files.reduce((n,f)=>n+f.size,0)>64*1024*1024)
     throw Error('Choose one or two ZIPs up to 64 MiB total');
   $('progress').hidden=false;
   $('progress').removeAttribute('value');
   for(const file of files){
    statusText('Opening '+file.name+'…');
    const data=await file.arrayBuffer();
    if(token!==serial)return;
    const entries=archive(new Uint8Array(data));
    if(entries.length+rows.length>128)throw Error('Over 128 sessions in selection');
    $('progress').max=entries.length;
    for(const [i,entry] of entries.entries()){
     statusText(file.name+' · checking session '+(i+1)+' of '+entries.length);
     let bytes,model;
     try{
       bytes=await entry.read();
       if(token!==serial)return;
       model=phrase(bytes,0).model;
     }catch(e){throw Error(entry.name+' · '+e.message)}
     const title=new TextDecoder().decode(bytes.slice(16,48)).replace(/[\x00-\x1f]/g,'').trim();
     const parts=entry.name.split('/');
     const name=parts.pop();
     const pack=parts.at(-1)?.toLowerCase()==='sessions'?parts.at(-2):parts.at(-1);
     rows.push({file:new File([bytes],name),pack:model+' · '+(pack||file.name),
                label:(title||'Untitled')+' — '+name});
     $('progress').value=i+1;
    }
   }
  }else{
   for(const file of files){
    if(/\.(ncs|syx|cpb)$/i.test(file.name)&&!file.name.startsWith('._'))
      rows.push({file,label:file.webkitRelativePath||file.name});
   }
   if(!rows.length)throw Error('No NCS, SYX or CPB found. Use the ZIP picker for archives');
  }
  if(token!==serial)return;
  selected=rows;
  const groups=new Map();
  for(const [i,row] of rows.entries()){
   if(row.pack&&!groups.has(row.pack)){
    const group=document.createElement('optgroup');group.label=row.pack;
    groups.set(row.pack,group);$('files').append(group);
   }
   (groups.get(row.pack)||$('files')).append(new Option(row.label,i));
  }
  $('archiveInfo').textContent=zip?rows.length+' projects · '+groups.size+' Packs · '+
    Array.from(groups.values(),g=>g.label+' ('+g.children.length+')').join(' / '):rows.length+' local files';
  $('load').disabled=false;
  $('auto').checked=zip;
  $('auto').onchange();
  statusText('Select a project or patch and preview it.');
 }catch(e){if(token===serial)statusText('Could not open selection. '+e.message+'. Current phrase unchanged.')}
 finally{if(token===serial)$('progress').hidden=true}
}
$('auto').onchange=()=>{$('block').disabled=$('auto').checked};
for(const id of ['one','folder','zip'])$(id).onchange=e=>{
 const files=Array.from(e.target.files);
 for(const other of ['one','folder','zip'])if(other!==id)$(other).value='';
 choose(files,id==='zip');
};
$('files').onchange=()=>{serial++;statusText('Selection changed. Preview to replace the current phrase.')};
$('load').onclick=async()=>{
 const token=++serial;
 try{
  const row=selected[$('files').value],file=row?.file;
  if(!file||file.size>200000)throw Error('Missing file or over 200,000 bytes');
  statusText('Reading '+file.name+'…');
  const bytes=new Uint8Array(await file.arrayBuffer());
  if(token!==serial)return;
  if(/\.syx$/i.test(file.name)){
    const msg=patch(bytes);
    if(!msg)throw Error('Expected one Tracks current-patch response (350 bytes)');
    $('result').textContent='Tracks Synth '+(msg.part+1)+' · 340 data bytes. Inspection only. No transmission or change to the phrase.';return
  }
  if(/\.cpb$/i.test(file.name)){
    if(bytes.length!==340||bytes.some(x=>x>127))throw Error('Only standalone 340-byte 7-bit patch candidates here. Full banks need the patch inspector.');
    $('result').textContent='340 seven-bit bytes. Size compatible with a patch payload, identity unconfirmed. Inspection only.';return
  }
  let block=$('block').valueAsNumber;
  if($('auto').checked){
    for(block=0;block<64;block++){
      if(bytes[0]===85&&block===16)block=48;
      if(phrase(bytes,block).notes.some(x=>x!==null))break;
    }
    if(block===64)throw Error('No hits in the supported 16-step windows');
  }
  const p=phrase(bytes,block);
  $('block').value=block;
  $('model').value=p.model;attach();
  pattern.notes=p.notes;pattern.velocity=p.velocity;draw();
  $('result').textContent=p.model+' · block '+$('block').value+' · '+p.notes.filter(x=>x!==null).length+' hits · '+row.label+'. Press Play. The original is unchanged.';
 }catch(e){if(token===serial)$('result').textContent=e.message+'. Current phrase unchanged.'}
};
let access,live;
function detach(){
 if(live){live.onmidimessage=null;live=null;link.port=$('port').value;link.stop();draw()}
 $('play').disabled=false;$('device').value='';
 $('midiState').textContent='Simulator active. No device output.';
}
function list(){
 $('device').replaceChildren(new Option('Simulator',''));
 for(const port of access.inputs.values())if(port.state==='connected')
   $('device').add(new Option(port.name+' · '+port.id,port.id));
 if(live)$('device').value=live.id;
}
$('permit').onclick=async()=>{
 try{
  if(!navigator.requestMIDIAccess)throw Error('Web MIDI unavailable');
  access=await navigator.requestMIDIAccess({sysex:false});
  list();
  access.onstatechange=()=>{if(live?.state==='disconnected')detach();list()};
  if(!live)$('midiState').textContent=$('device').length>1?'Choose one input. No output.':'No inputs connected. Simulator available.';
 }catch(e){$('midiState').textContent='MIDI unavailable or denied. Simulator available.'}
};
$('device').onchange=()=>{
 const next=access?.inputs.get($('device').value);
 detach();stop();
 if(!next)return;
 live=next;link.port=next.id;$('device').value=live.id;$('play').disabled=true;
 $('midiState').textContent='Listening to '+live.name+' only. Stop returns to simulator.';
 live.onmidimessage=e=>{
   if(live!==next)return;
   link.input({port:next.id,bytes:e.data,time:performance.now()});
   if(e.data[0]!==248||link.ticks%6===0)draw();
 };
};
