'use strict';
// APC Live's optional overlay (../live/live.js), driven by the Standard pad
// map. Captions are a separate layer so the Mk2 LEDs never need repainting
// just to hide the text, and the original panel keeps input ownership.
function initCaptions(device, checkbox, external=null) {
  const root=device.shadowRoot;
  const preference='minimidi.apc.live.labels';
  const style=document.createElement('style');
  style.textContent=[
    '.caption{position:absolute;z-index:3;inset:0;display:grid;place-content:center;font:700 1.16cqw/1.12 Arial,sans-serif;letter-spacing:0;text-transform:none;color:#101419;white-space:pre;text-shadow:0 0 .24cqw #fff9;pointer-events:none}',
    '.caption.dark{color:#fff;text-shadow:0 1px 3px #000,0 0 2px #000}',
    '.track .cap{display:grid;place-content:center;font-size:.96cqw;color:#1c1c22;letter-spacing:0;text-transform:none}',
    '.knob .legend{font-size:1.04cqw;letter-spacing:0;text-transform:none}',
    ':host([data-blind]) :is(.knob .legend,.key .legend,.octave){display:none}',
    '.pad.mark .cap{outline:.2cqw solid white;outline-offset:-.2cqw}',
    '.pad.selected .cap{box-shadow:0 0 0 .11cqw #fff9}',
    '.deck .pad:not([data-led]) .cap{background:#414349}',
    '.scene[data-led] .legend{color:#94ffbd}',
    '@container(max-width:739px){.caption{font-size:1.95cqw}.knob .legend,.track .cap{font-size:1.65cqw}}',
    '.caption.long{font-size:1.04cqw}@container(max-width:739px){.caption.long{font-size:1.85cqw}}',
    '@container(max-width:500px){.caption{font-size:2.13cqw}.knob .legend,.track .cap{font-size:1.98cqw}}'
  ].join('');
  root.append(style);
  const buttons=[...root.querySelectorAll('button')];
  const tiles=[...root.querySelectorAll('.pad')].map(button=>{
    const label=button.appendChild(document.createElement('span'));
    label.setAttribute('aria-hidden','true');
    return {button,label};
  });
  const soft=[...root.querySelectorAll('.scene:not(.stop)')].map(button=>{
    const label=button.querySelector('.legend');
    return {button,label,printed:label.textContent};
  });
  const tracks=[...root.querySelectorAll('.track')];
  const knobs=[...root.querySelectorAll('.knob')];
  checkbox.checked=(external?external.preference():read(preference))!=='off';
  function name(button,text){
    if(button.getAttribute('aria-label')!==text) button.setAttribute('aria-label',text);
    if(checkbox.checked && button.title!==text) button.title=text;
  }
  function put(el,value){ if(el.textContent!==value) el.textContent=value }
  function mode(){
    device.toggleAttribute('data-blind',!checkbox.checked);
    buttons.forEach(b=>{
      if(checkbox.checked) b.title=b.getAttribute('aria-label')||'';
      else b.removeAttribute('title');
    });
  }
  function paintPad(i,p,labelText){
    const {button,label}=tiles[i];
    const on=checkbox.checked;
    const light=device.led(external?external.address(i):ledOrder(i));
    const rgb=light?.color.match(/[a-f0-9]{2}/ig)?.map(v=>parseInt(v,16));
    const dark=!rgb || (rgb[0]*.299+rgb[1]*.587+rgb[2]*.114)*light.brightness/100<140;
    const value=p.caption??[p.name,p.detail].filter(Boolean).join('\n');
    put(label,on?value:'');
    label.className='caption'+(dark?' dark':'');
    label.classList.toggle('long',value.split('\n').some(line=>line.length>=7));
    name(button,labelText||'Unused pad '+(i+1));
    button.classList.toggle('mark',on&&!!p.focused);
    button.classList.toggle('selected',on&&!!p.column);
    return !dark;
  }
  function controls(){
    const on=checkbox.checked;
    if(external){
      const labels=external.controls();
      soft.forEach(({button,label,printed},i)=>{
        put(label,on&&labels.scenes[i]?labels.scenes[i]:printed);
        name(button,'Scene '+(i+1)+' · '+(labels.scenes[i]||printed));
      });
      tracks.forEach((b,i)=>{
        put(b.querySelector('.cap'),on?labels.tracks[i]:'');
        name(b,'Track '+(i+1)+' · '+labels.tracks[i]);
      });
      knobs.forEach((b,i)=>{
        put(b.querySelector('.legend'),on?labels.knobs[i]:'');
        name(b,'Knob '+(i+1)+' · '+labels.knobs[i]);
      });
      return;
    }
    const inSteps=page===2&&!picker;
    const scenes=studio.active?['','Page −','Page +','','']:inSteps?steps.scenes():[
      page<=1?'Slots':'',page===5?'Bank −':'Prev',page===5?'Bank +':'Next',
      page===0?(panelB.active?'View A':'View B'):page===3&&patch.midi.from===0?'Follow':'Back',
      page===5?'Apply':page===3||page===4?'Cable':page===1&&target!==-1?'Clear':''
    ];
    soft.forEach(({button,label,printed},i)=>{
      const action=picker?'':scenes[i];
      put(label,on&&action?action:printed);
      name(button,'Scene '+(i+1)+' · '+(action||printed));
    });
    tracks.forEach((b,i)=>{
      const action=studio.active?'':inSteps&&steps.shift&&[2,3].includes(i)?(i===2?'Pat −':'Pat +'):
        i<6?pages[i]:i===6?'1–8':'9–16';
      put(b.querySelector('.cap'),on?action:'');
      name(b,'Track '+(i+1)+' · '+action);
    });
    knobs.forEach((b,i)=>{
      const number=half*8+i;
      const value=studio.active?studio.knobLabel(i+1):padNumber(number)+' · '+Math.round(rack.slots[number].volume*100)+'%';
      put(b.querySelector('.legend'),on?value:'');
      name(b,studio.active?'Knob '+(i+1)+' · '+value:'Slot '+value+' level');
    });
  }
  function refresh(){mode();if(external)external.repaint();else drawPads();controls()}
  checkbox.addEventListener('change',()=>{
    try{localStorage.setItem(preference,checkbox.checked?'on':'off')}catch{}
    refresh();
  });
  window.addEventListener('storage',e=>{
    if(e.key===preference){
      checkbox.checked=e.newValue!=='off';
      if(external||page!==6) refresh();else mode();
    }
  });
  // The controller updates key tooltips itself on octave changes.
  new MutationObserver(changes=>{
    if(!checkbox.checked) for(const {target} of changes) target.removeAttribute('title');
  }).observe(root.querySelector('.keybed'),{subtree:true,attributes:true,attributeFilter:['title']});
  mode();
  return {paintPad,controls};
}
