'use strict';
const $=id=>document.getElementById(id);
const local=typeof window.alphaCommand!=='function';
const players=['Alpha','Bravo','Charlie','Delta'];
const parts=['Reed · dry','Octave · +12','Stereo echo','Halo · next bar'];
for(let i=0;i<4;i++){
  const card=document.createElement('article');
  card.id='player'+i;
  card.innerHTML='<label><input id="part'+i+'" type="checkbox" checked '+(i?'':'disabled')+'>'+players[i]+'</label><p>'+parts[i]+'</p><output id="meter'+i+'">Idle</output><button data-run disabled aria-pressed="false" id="solo'+i+'">Solo '+players[i]+'</button>';
  $('players').append(card);
  $('solo'+i).onclick=()=>act('solo '+(i+1));
}
let running=false,wire,loop,current,clock,frames=0,at=0,last='',inFlight=false;
const historyPCM=[new Float32Array(96000),new Float32Array(96000)];
const transport=()=>document.dispatchEvent(new Event('input'));
function run(on){
  running=on;
  document.querySelectorAll('[data-run]').forEach(b=>b.disabled=!on);
  $('start').disabled=on;
  if(!on){clearInterval(loop);transport();frames=at=0;}
}
function log(text){
  const li=document.createElement('li');
  li.textContent=text;
  $('audit').prepend(li);
  if($('audit').children.length>24)$('audit').lastChild.remove();
}
const letters=mask=>players.filter((_,i)=>mask&(1<<i)).map(n=>n[0]).join('')||'none';
function display(line){
  const fields=line.trim().split(' ');
  if(fields.shift()!=='Q'||fields.length!==30)throw Error('No current Alpha state');
  const [k,revision,id,target,applied,result,need,got,mask,room,cut,solo,dry,held,answers,b,c,bad,clips,boot,peak,pa,pb,pc,pd,genA,genB,genC,hash,take]=fields.map((v,i)=>i===5?v:Number(v));
  current={k,revision,id,cut};
  $('show').textContent='Bar '+(1+Math.floor(k/2000))+' · '+held+' keys held · Revision '+revision+' · '+(dry?'Dry only':solo?players[solo-1]+' solo':'Full mix')+' · '+(room?'Long':'Short')+' room';
  const tally=[k+' blocks',b+' returns',c+' returns',boot?answers+' replies':'Waiting'];
  for(let i=0;i<4;i++){
    const enabled=!i||!!(mask&(1<<i));
    $('player'+i).className=(cut&(1<<i))?'blocked':enabled?'selected':'';
    $('solo'+i).setAttribute('aria-pressed',String(solo===i+1));
    const gen=[genA,genB,genC,boot][i], level=[pa,pb,pc,pd][i];
    $('meter'+i).textContent=((cut&(1<<i))?'Return cut':tally[i])+' · peak '+level+' · gen '+gen;
  }
  $('cut').textContent=cut?'Restore Charlie':'Cut Charlie';
  const pending=['waiting','ready'].includes(result);
  $('apply').disabled=$('stale').disabled=pending;
  const verdict={ok:'Ready for an edit',applied:'Applied at block '+target,
    stale:'Rejected · old revision',missing:'Rejected · missing '+letters(need&~got)+' vote',
    ready:'Approved for block '+target,waiting:'Waiting for '+letters(need&~got),
    unavailable:'Unavailable · check the worker binding'}[result]||result;
  $('verdict').textContent=verdict+(id?' · votes '+letters(got)+' / '+letters(need):'');
  const mark=id+' '+result+' '+got;
  if(mark!==last){
    log('Block '+k+' · '+verdict+' · live '+letters(mask|1)+' · revision '+revision);
    last=mark;
  }
  if(bad||clips)$('event').textContent='Dry errors '+bad+' · clips '+clips;
}
async function refresh(){
  if(inFlight||!running)return;
  inFlight=true;
  try{
    if(local){
      const n=Math.min(250,Math.max(1,Math.floor(performance.now()-clock)));
      clock=performance.now();
      const p=wire.advance(n);
      if(!p)throw Error('Two-minute take finished. Start another rehearsal.');
      const src=new Int16Array(wire.memory.buffer,p,n*96);
      for(let j=0;j<src.length;j+=2){
        historyPCM[0][at]=src[j]/32768;
        historyPCM[1][at]=src[j+1]/32768;
        at=(at+1)%96000;
      }
      frames=Math.min(frames+48*n,96000);
    }
    const s=await send('state');
    if(running)display(s);
  }catch(e){run(false);$('event').textContent=e.message;}
  finally{inFlight=false;}
}
async function send(line){
  if(!local)return window.alphaCommand(line);
  const bytes=new Uint8Array(wire.memory.buffer);
  bytes.set(new TextEncoder().encode(line+'\0'),wire.ptr);
  const p=wire.control(wire.ptr);
  return new TextDecoder().decode(bytes.subarray(p,bytes.indexOf(0,p)));
}
async function act(line){
  if(!running)return;
  transport();
  try{
    const reply=await send(line);
    log(line+' → '+reply);
    if(line==='panic'){
      run(false);$('show').textContent='Panic · stopped';$('verdict').textContent='Silent';
      for(let i=0;i<4;i++){
        $('player'+i).className='';$('meter'+i).textContent='Idle';
        $('solo'+i).setAttribute('aria-pressed','false');
      }
    }else if(running)display(await send('state'));
  }catch(e){$('event').textContent=e.message;}
}
function edit(stale){
  if(!current)return;
  let parts=0;
  for(let i=1;i<=3;i++)if($('part'+i).checked)parts|=1<<i;
  act('edit '+(current.id+1)+' '+(current.revision-Number(stale))+' '+parts+' '+$('room').value);
}
$('apply').onclick=()=>edit(false);
$('stale').onclick=()=>edit(true);
$('dry').onclick=()=>act('dry');
$('mix').onclick=()=>act('mix');
$('cut').onclick=()=>act(current.cut?'cut 0':'cut 4');
$('panic').onclick=()=>act('panic');
window.quartetAudio=()=>{
  if(!frames)throw Error('No rehearsal');
  return historyPCM.map(w=>Float32Array.from({length:frames},(_,j)=>w[(96000+at-frames+j)%96000]));
};
$('start').onclick=async()=>{
  $('event').textContent='';last='';current=null;
  if(local){wire.start();wire.advance(40);}
  run(true);clock=performance.now();
  await refresh();
  if(running)loop=setInterval(refresh,local?40:350);
};
if(local){
  fetch('quartet.wasm').then(r=>r.arrayBuffer()).then(buf=>WebAssembly.instantiate(buf,{})).then(result=>{
    const mod=result.instance.exports;
    mod._initialize();wire={...mod,ptr:mod.malloc(96)};
    $('start').disabled=false;
  }).catch(()=>$('event').textContent='Load failed. Reload the rehearsal.');
}else{
  $('start').textContent='Read Alpha';$('start').disabled=false;
  $('listen').hidden=$('sound').hidden=true;
  $('show').textContent='Waiting for Alpha';
  document.querySelector('nav small').textContent='R144 · PRIVATE';
  $('about').textContent='Only Alpha receives commands. Closing this window does not stop the armed take.';
}
