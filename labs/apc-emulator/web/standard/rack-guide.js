'use strict';
// The port names are musical. The study ABI uses two windows on either side.
// Keep the special layouts next to the descriptions used by the editor.
const ModuleGuide=(()=>{
  const api=[
    ['c.a, c.b','Read-only input windows. Use c.a->audio[i] or c.a->notes[k].'],
    ['c.out, c.second','Writable windows. Write every entry you own, including released notes.'],
    ['frames, sampleRate','32 samples per call at 48,000 Hz. One block lasts about 667 µs.'],
    ['Sample, keys, one','Sample is a signed 16-bit integer. keys is 128. one is 1024, the Q10 representation of 1.0.'],
    ['audio[i]','32 signed Q15 samples. −32768 represents −1.0, 16384 represents +0.5.'],
    ['notes[k]','128 held velocities. Keys run from 0 to 127. Zero means released.'],
    ['value','One signed Q10 value. The module defines its meaning.'],
    ['c.p[0] … c.p[3]','Four signed Q10 controls. Divide by one (1024) only when you want whole units.'],
    ['c.control<0>()','Whole units from p[0], truncated towards zero. Keep the raw value for fractional controls.'],
    ['c.word<0>()','Reference to state[0]. The first 64 signed 32-bit words are always available. Larger kernels declare extra words. Each instance starts at zero and retains its own state.'],
    ['clip(x)','Opt in to saturation at −32768 and 32767 before writing a sample.'],
    ['limit(x, lo, hi)','Clamp an integer to the inclusive interval.'],
    ['copyNotes(c.a, c.out)','Copy all 128 velocities. Audio and value are unchanged.']
  ];
  function bindings(key){
    const t=RackModel.types[key],kind=t.kind||key,rows=[];
    const row=(direction,pin,type,field)=>rows.push({direction,pin,type,field});
    const inputs=Object.entries(t.inputs).filter(([pin])=>!Object.hasOwn(t.parameters,pin));
    const host=(name,field)=>row('Host',name,'',field);
    const locations={
      'sequencer.record':'a->notes','sequencer.transport':'b->value (Q10 mode override)',
      'gate.thru':'second->notes','gate.sound':'out->audio',
      'surface.keys':'out->notes','surface.action':'second->value','surface.value':'out->value',
      'buttons.action':'second->value','buttons.value':'out->value',
      'channelMux.out':'out + second · notes and value (channel)',
      'channelDemux.a':'out->notes + out->value (channel)',
      'channelDemux.b':'second->notes + second->value (channel)',
      'audioMux.out':'out->audio (L) + out->notes[0..63] (R, Q15 bytes)',
      'audioDemux.in':'a->audio (L) + a->notes[0..63] (R, Q15 bytes)'
    };
    if(['midiIn','surface'].includes(key)) host('Key window','a->notes');
    if(key==='audioIn') host('Audio window','a->audio');
    if(kind==='buttons'||key==='cc'||t.kind==='surface') host('Control','a->value');
    for(const [direction,pins,windows] of [
      ['In',inputs,['a','b']],['Out',Object.entries(t.outputs),['out','second']]
    ]){
      for(const [i,[pin,type]] of pins.entries()){
        let field=locations[key+'.'+pin]||locations[kind+'.'+pin];
        if(!field&&windows[i]) field=windows[i]+'->'+({midi:'notes',audio:'audio',parameter:'value',command:'value'}[type]);
        if(key==='arp'&&pin==='clock'||
          key==='surface'&&pin!=='keys') field='Host routing only';
        if(key==='channelDemux'&&direction==='In') field='a->notes + a->value (channel)';
        row(direction,pin,type,field);
      }
    }
    if(kind==='leds') host('Pixel levels','out->notes');
    if(key==='oled'){
      host('ASCII line','out->notes + out->value');
      host('OLED pixel columns','second->notes[0..127]');
    }
    if(t.stateWords>64)host('Private state',t.stateWords+' words · '+(t.stateWords*4)+' bytes per instance');
    if(t.kind==='surface') host('Panel feedback','second->notes');
    if(key==='audioOut') host('Audio monitor','out->audio');
    if(key==='midiOut') host('MIDI monitor','out->notes');
    return rows;
  }

  // A new body inherits the selected instance's ports, controls and state.
  function starter(key){
    const t=RackModel.types[key];
    // Keep working pack/unpack and device adapter code in the specialized starters.
    if(['audioMux','audioDemux','channelMux','channelDemux','midiMux','oled'].includes(key)||
      ['surface','buttons','leds'].includes(t.kind))
      return ArmStudy.source(key,'// Adapt this mapping for your module.\n'+ArmStudy.kernel(key));
    const outputs=Object.values(t.outputs);
    if(key==='gate') outputs.reverse();
    if(key==='surface') outputs.length=1;
    if(key==='midiOut'||key==='audioOut') outputs.push(t.inputs.in);
    const lines=['// Replace this block with your processing.'];
    for(const [index,type] of outputs.entries()){
      const side=index?'second':'out';
      if(type==='audio') lines.push('for (unsigned i = 0; i < frames; ++i) {',
        '  c.'+side+'->audio[i] = '+(t.kind==='generator'?'0':key==='gate'?'c.b->audio[i]':'c.a->audio[i]')+';','}');
      if(type==='midi') lines.push(key==='analysis'?'for (unsigned k = 0; k < keys; ++k) c.out->notes[k] = 0;':'copyNotes(c.a, c.'+side+');');
      if(type==='parameter') lines.push('c.'+side+'->value = '+(t.op?'c.p[0]':'c.a->value')+';');
    }
    return ArmStudy.source(key,lines.join('\n'));
  }
  const examples=[
    {title:'Audio gain',key:'audioChannel',params:[50],result:'Peak 8192 Q15',
      explanation:'Set level to 50%. The ramp has a peak magnitude of 16384. Multiply before dividing to preserve precision.',
      body:`const int percent = c.control<0>();
for (unsigned i = 0; i < frames; ++i) {
  int x = c.a->audio[i];
  c.out->audio[i] = clip(x * percent / 100);
}`},
    {title:'Transpose',key:'transpose',params:[12],result:'MIDI note 72',
      explanation:'Shift key 60 up an octave. Looking up the source of each output key also clears notes after release.',
      body:`const int shift = c.control<0>();
for (int k = 0; k < int(keys); ++k) {
  int input = k - shift;
  c.out->notes[k] = input >= 0 && input < int(keys)
    ? c.a->notes[input] : 0;
}`},
    {title:'One-block delay',key:'audioDelay',params:[],result:'Peaks 0 → 16384 Q15',
      explanation:'Keep one block in the first 32 state words. Read each old sample before writing its replacement. Two calls share one state area.',
      body:`for (unsigned i = 0; i < frames; ++i) {
  c.out->audio[i] = clip(c.state[i]);
  c.state[i] = c.a->audio[i];
}`},
    {title:'Parameter math',key:'add',params:[1.5,2],result:'Value 3584 Q10',
      explanation:'Add 1.5 and 2 as raw Q10 controls. The output is 3.5 × 1024. Converting to whole numbers first would lose the fraction.',
      body:`c.out->value = c.p[0] + c.p[1];`}
  ];
  function create({E,btn,saveFile}){
    let open=false,tab='Start',lesson=0,report='',worker,timer;
    const tabs=['Start','Ports','API','Examples','Header'];
    const code=text=>`<pre class="guideCode" tabindex="0">${E(text)}</pre>`;
    const list=rows=>`<dl>${rows.map(([name,detail])=>`<div><dt><code>${E(name)}</code></dt><dd>${E(detail)}</dd></div>`).join('')}</dl>`;
    const example=()=>examples[lesson];
    const demo=()=>ArmStudy.source(example().key,example().body);
    function ports(n){
      const params=Object.entries(n.definition.parameters);
      return `<h4>${E(n.label)} · ${E(n.id)}</h4><p>Window members use the block argument <code>c</code>. For example, read <code>c.a-&gt;audio[i]</code>.</p>
        ${list(bindings(n.module).map(r=>[r.direction+' · '+r.pin+(r.type?' ('+r.type+')':''),r.field==='Host routing only'?r.field:'c.'+r.field.replaceAll(' + ',' + c.')]))}
        <h4>Controls in compiler order</h4>
        ${params.length?list(params.map(([pin,p],i)=>['c.p['+i+'] · '+pin,
          n.params[pin]+p.unit+' → '+Math.round(n.params[pin]*1024)+' Q10 · range '+p.min+' to '+p.max+p.unit])):'<p>No controls on this module.</p>'}
        <p>A C++ edit keeps the same rack connections. Use Design to change cables and parameter ranges. The compiler test uses the displayed settings with synthetic inputs.</p>`;
    }
    function content(n){
      if(tab==='Ports') return ports(n);
      if(tab==='API') return `<h4>Block contract · study-v1-q15</h4>${list(api)}
        <p>The host supplies four windows and one state area. Work in a wider integer type where needed. Choose rounding and clipping explicitly. Keep state in the supplied words. A fresh class instance handles each block.</p>
        <p>Keep this path bounded. Avoid allocation, blocking I/O, locks and global constructors. The test worker supplies synthetic inputs. Browser playback runs separately.</p>`;
      if(tab==='Header') return `<h4>minimidi.hpp · v1</h4>
        <p>This is the complete header in the compiler’s virtual directory. Include it with double quotes. The toolchain runs freestanding C++17 with <code>-Os -nostdinc -fno-exceptions -fno-rtti</code>.</p>
        <p>System headers, the C++ standard library and the Pico SDK are unavailable here. Arm uses soft-float. Some operations need runtime helpers. RP2040 includes integer division and wide multiplication helpers. Check the linker report for unresolved functions.</p>
        ${btn('cppHeader','Download minimidi.hpp')}${code(globalThis.miniMidiHeader)}`;
      if(tab==='Examples'){
        const s=example();
        return `<div class="rack-row"><label>Example<select id="moduleLesson">${examples.map((x,i)=>`<option value="${i}" ${i===lesson?'selected':''}>${x.title}</option>`).join('')}</select></label>
          ${ArmStudy.available()?btn('guideRun',worker?'Cancel test':'Run in WASM',false,'hot'):''}${btn('guideSave','Download example')}</div>
          <p>${s.explanation}</p><p>Expected · <strong>${s.result}</strong>. This test leaves the selected module unchanged.</p>
          <output id="lessonReport" role="status">${E(report)}</output>${code(demo())}`;
      }
      return `<h4>Your first module</h4>
        <ol><li>Pick a rack node above. <b>Ports</b> shows its windows and the order of its controls.</li>
        <li>Include <code>"minimidi.hpp"</code>, derive from <code>minimidi::Module</code> and implement <code>void process(Block&amp; c) noexcept</code>. The last line exports <code>rack_process</code>.</li>
        <li>Select <b>WebAssembly</b>, build and choose <b>Test 32 frames</b>. Build for the target board to refresh its memory usage. <b>Save plan</b> keeps your edits.</li></ol>
        <h4>Starter for ${E(n.label)}</h4>
        <p>${n.definition.kind==='generator'?'The template forwards MIDI and starts with silent audio. ':''}<b>Use template</b> replaces the source for this instance. <b>Undo replacement</b> restores it until you edit again. Rebuild to update code size.</p>
        <div class="rack-row">${btn('cppStarter:guide','Use template',false,'hot')+btn('cppHeader:guide','Download minimidi.hpp')}</div>
        ${code(starter(n.module))}`;
    }
    function render(n){
      return `<details id="moduleGuide" ${open?'open':''}><summary>Module guide <small>Template · Ports · API · Examples · Header</small></summary>
        <div class="guideTabs">${tabs.map(k=>btn('lesson:'+k,k,k===tab)).join('')}</div>
        <div class="guideBody"><a class="nativeLink" href="${location.protocol==='file:'?'https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/':'native/'}#guide">Multi-file SDK and board guide ↗</a>${content(n)}</div></details>`;
    }
    function stop(){
      clearTimeout(timer);
      if(worker){worker.terminate();worker=null;report=''}
    }
    function run(update){
      if(worker){stop();update();return}
      const s=example();
      function finish(msg){stop();report=msg;update()}
      const params=Array.from({length:4},(_,i)=>Math.round((s.params[i]??0)*1024));
      worker=ArmStudy.start({target:'wasm32',text:demo(),example:{params,repeat:s.key==='audioDelay'}},data=>{
        if(!data.done) return;
        if(!data.example) return finish(data.log);
        const [first,second]=data.example;
        const got=second?'Peaks '+first.peak+' → '+second.peak+' Q15':s.key==='transpose'?'MIDI note '+first.firstKey:
          s.key==='add'?'Value '+first.value+' Q10':'Peak '+first.peak+' Q15';
        finish((got===s.result?'Passed':'Check result')+' · '+got);
      });
      timer=setTimeout(()=>finish('Example timed out. Try running it again.'),45000);
      report='Building example locally…';update();
    }
    function show(section='Start'){open=true;tab=section}
    function select(i){stop();lesson=i;report=''}
    return {render,stop,run,show,select,download:()=>saveFile(demo(),example().key+'.cpp'),
      set open(v){open=v;if(!v) stop()},reset(){stop();open=false;tab='Start';select(0)}};
  }
  return {create,bindings,starter,examples};
})();
