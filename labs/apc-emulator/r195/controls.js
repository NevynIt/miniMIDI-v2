let selected=[],serial=0;
function choose(files){
 serial++;selected=[];
 $('files').replaceChildren();$('load').disabled=true;
 if(files.length>2048){$('result').textContent='Over 2048 entries. Choose one session.';return}
 selected=Array.from(files).filter(f=>/\.(ncs|syx|cpb)$/i.test(f.name)&&!f.name.startsWith('._'));
 selected.forEach((f,i)=>$('files').add(new Option(f.webkitRelativePath||f.name,i)));
 $('load').disabled=!selected.length;
 $('result').textContent=selected.length?selected.length+' candidate files. Select one to preview.':'No session or patch found. Unzip Packs first. Samples alone are unsupported.';
}
for(const id of ['one','folder'])$(id).onchange=e=>choose(e.target.files);
$('load').onclick=async()=>{
 const token=++serial;
 try{
  const file=selected[$('files').selectedIndex];
  if(!file||file.size>200000)throw Error('Missing file or over 200,000 bytes');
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
  const p=phrase(bytes,$('block').valueAsNumber);
  $('model').value=p.model;attach();
  pattern.notes=p.notes;pattern.velocity=p.velocity;draw();
  $('result').textContent=p.model+' · block '+$('block').value+' · '+p.notes.filter(x=>x!==null).length+' hits. Press Play. The original is unchanged.';
 }catch(e){$('result').textContent=e.message+'. Current phrase unchanged.'}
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
