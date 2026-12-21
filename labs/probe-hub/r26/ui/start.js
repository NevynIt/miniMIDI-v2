function bind() {
  for(let n=64;n<=8192;n*=2) $('size').add(new Option(n.toLocaleString('en-US')+' frames',n));
  all('[data-scene]').forEach(button=>button.onclick=()=>load(button.dataset.scene));
  all('[data-view]').forEach(button=>button.onclick=()=>{setMode(button.dataset.view);drawWave();preview.play();});
  for(const name of ['link','lane','port','gain']) $(name).oninput=e=>{
    state[name]=+e.target.value;
    render();
  };
  $('size').oninput=e=>{
    const f=(state.frame-state.first)/(state.n-1);
    state.n=+e.target.value;
    state.first=state.frame-Math.round(f*(state.n-1));
    render();
  };
  $('position').oninput=e=>move(+e.target.value);
  $('start').onchange=e=>move(Math.round(+e.target.value));
  $('prev').onclick=()=>{move(state.first-state.n/2);preview.play();};
  $('next').onclick=()=>{move(state.first+state.n/2);preview.play();};
  $('flood').onchange=e=>{state.flood=Number(e.target.checked); render();};
  $('clip').onclick=()=>cursor(state.first+data.stats[9],true);
  $('reset').onclick=()=>load(scene);
  $('timingLink').onclick=()=>{$('cost').open=true;};
  for(const name of ['link','lane','port','gain','size','start','position','flood'])
    $(name).addEventListener('change',()=>preview.play());
  $('screen').onpointerup=listenAtCursor;
  $('screen').onkeyup=e=>{
    if (/^(Arrow|Home|End)/.test(e.key)) listenAtCursor();
  };
  $('screen').onkeydown=e=>{
    const step=e.shiftKey?32:1;
    const dest={Home:state.first,End:state.first+state.n-1,
      ArrowLeft:state.frame-step,ArrowRight:state.frame+step,
      ArrowDown:state.frame-step,ArrowUp:state.frame+step};
    if(Object.hasOwn(dest,e.key)) {
      e.preventDefault();
      cursor(dest[e.key]);
    }
  };
  function locate(e) {
    const rect=$('wave').getBoundingClientRect();
    const [l,r]=edges(rect.width);
    cursor(state.first+Math.round((e.clientX-rect.left-l)*(state.n-1)/(r-l)));
  }
  $('screen').onpointerdown=e=>{
    $('screen').setPointerCapture(e.pointerId);
    $('screen').focus({preventScroll:true});
    locate(e);
  };
  $('screen').onpointermove=e=>{if($('screen').hasPointerCapture(e.pointerId)) locate(e);};
  $('fft').onpointermove=e=>{
    hot=e.clientX-$('fft').getBoundingClientRect().left;
    spectrum();
  };
  $('fft').onpointerleave=()=>{hot=-1;spectrum();};
  new ResizeObserver(()=>{drawWave();spectrum();}).observe(document.querySelector('.compare'));
}
let wasm;
try {
  wasm=new WebAssembly.Module(Uint8Array.from(atob(packet),ch=>ch.charCodeAt(0)));
  if(WebAssembly.Module.imports(wasm).length) throw Error('Expected an isolated module.');
  api=new WebAssembly.Instance(wasm).exports;
  api._initialize();
  bind();
  timing();
  load(scene,false);
} catch(e) {failure(e);}
