'use strict';
// Like APC Live, open MIDI only on request. The study treats the chosen
// input as musical keys. Panel commands and LED output stay on the page.
function initMidiKeyboard(){
  const button=$('connect'), bar=$('midiBar'), device=$('midiDevice');
  const ports=$('midiPort'), filter=$('midiChannel'), close=$('closeMidi');
  const status=$('midiStatus'), event=$('midiEvent');
  const channels=range(16).map(keyboardChannel);
  const lights=apc.shadowRoot.querySelectorAll('.key');
  let access=null, selected='', input=null, session=0;
  for(let i=0;i<16;i++) filter.add(new Option('Channel '+(i+1),i));

  function showRoute(){
    if(!input?.onmidimessage) return;
    const route=studio.active?'Rack · '+studio.name:page===2&&!picker?'Steps · Slot '+padNumber(slot):
      rack.follow?'Keys → Slot '+padNumber(slot):'Keys → APC routes';
    const message=engine.sounding()?route:'Connected · Sound off';
    if(status.textContent!==message) status.textContent=message;
  }
  function paintKeys(){
    const base=48+12*apc.octave;
    for(const key of lights){
      const pitch=base+Number(key.dataset.index);
      key.toggleAttribute('data-midi',channels.some(c=>c.down(pitch)));
    }
  }
  new MutationObserver(paintKeys).observe(apc.shadowRoot.querySelector('.octave'),{childList:true});
  function reset(){
    for(const channel of channels) channel.reset();
    event.textContent='';
    paintKeys();
    if(page===2&&!picker) drawPads();
    meter();
  }
  function receive({data}){
    if(document.hidden||data.length!==3) return;
    const [code,n,v]=data, channel=code&15;
    if(+filter.value!==-1&&+filter.value!==channel) return;
    if((code&240)===176&&n<120&&studio.active&&studio.receive(channel+1,n,v))
      event.textContent='CC '+n+' · '+v+' · Ch '+(channel+1);
    if(!channels[channel].receive(code,n,v)) return;
    if((code&240)===144&&v)
      event.textContent=pitch(n)+' · v'+v+' · Ch '+(channel+1);
    paintKeys();
  }
  function detach(){
    if(!input) return;
    const old=input;
    input=null;
    old.onmidimessage=null;
    old.close().catch(()=>{});
    button.classList.remove('linked');
    reset();
  }
  async function refresh(){
    const available=[...access.inputs.values()].filter(p=>p.state==='connected');
    // Keep an unplugged keyboard selected by ID. Never switch to a different
    // device because it happens to be the last one connected.
    if(!selected&&available.length===1) selected=available[0].id;
    const next=available.find(p=>p.id===selected);
    const placeholder=new Option(selected&&!next?'Keyboard disconnected':'Choose an input','');
    placeholder.disabled=true;
    ports.replaceChildren(placeholder);
    for(const p of available) ports.add(new Option(p.name||p.id,p.id));
    ports.value=next?.id||'';
    ports.disabled=!available.length;
    filter.disabled=!next;
    if(next&&input===next) return;
    detach();
    if(!next){
      status.textContent=selected?'Reconnect your keyboard or select another.':
        available.length?'Choose the keys port.':'No MIDI inputs yet. Plug in a keyboard.';
      return;
    }
    input=next;
    const token=++session;
    status.textContent='Opening keyboard…';
    try{
      await next.open();
      if(token!==session||input!==next||next.state!=='connected') return;
      next.onmidimessage=receive;
      button.classList.add('linked');
      showRoute();
    }catch{
      if(token!==session||input!==next) return;
      input=null;
      ports.value='';
      status.textContent='Could not open this input. Select a port to retry.';
    }
  }
  function toggleBar(open){
    bar.hidden=!open;
    button.setAttribute('aria-expanded',open);
    const label=access?'Disconnect':'Connect';
    button.firstElementChild.textContent=label+' ';
    button.title=label+' MIDI';
    button.setAttribute('aria-label',button.title);
    device.hidden=filter.hidden=!access;
    close.hidden=!!access;
  }
  function disconnect(){
    session++;
    if(access) access.onstatechange=null;
    access=null;
    detach();
    selected='';
    ports.replaceChildren();
    button.disabled=false;
    toggleBar(false);
  }
  button.onclick=async()=>{
    if(access){disconnect();return}
    toggleBar(true);
    if(!navigator.requestMIDIAccess){
      status.textContent=window.isSecureContext?'Web MIDI is unavailable here. Try Chrome or Edge.':
        'Open the HTTPS site or localhost to use Web MIDI.';
      return;
    }
    const token=++session;
    button.disabled=true;
    status.textContent='Allow MIDI access in your browser.';
    try{
      const granted=await navigator.requestMIDIAccess({sysex:false});
      if(token!==session) return;
      access=granted;
    }catch(error){
      if(token!==session) return;
      if(['SecurityError','NotAllowedError'].includes(error.name))
        status.textContent='MIDI access blocked. Allow MIDI in site settings and try again.';
      else if(error.name==='InvalidStateError')
        status.textContent='The browser could not start MIDI. Check MIDI in your system settings and retry.';
      else status.textContent='MIDI unavailable. Check your keyboard and try again.';
      return;
    }finally{
      if(token===session) button.disabled=false;
    }
    access.onstatechange=({port})=>{
      if(port.type==='input') refresh();
    };
    toggleBar(true);
    refresh();
  };
  close.onclick=disconnect;
  ports.onchange=()=>{selected=ports.value;refresh()};
  filter.onchange=reset;
  window.addEventListener('blur',()=>{if(input) reset()});
  window.addEventListener('pagehide',disconnect);
  toggleBar(false);
  return {reset,showRoute};
}
