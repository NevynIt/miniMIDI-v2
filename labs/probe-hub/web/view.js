'use strict';
const byId=id=>document.getElementById(id);
const log=byId('log');
function append(command, result) {
  const block=document.createElement('div'), prompt=document.createElement('b');
  prompt.textContent='› '+command+'\n';
  block.append(prompt,document.createTextNode(result));
  if(result.startsWith('ERR')) block.classList.add('err');
  log.append(block);
  while(log.children.length>120)log.firstElementChild.remove();
  log.scrollTop=log.scrollHeight;
}
if (!new URLSearchParams(location.search).has('four')) ProbeLab().then(mod=>{
  const run=mod.cwrap('simulate','string',['string']), value=mod._value;
  const slots=[1,2,3].map(i=>{
    const row=document.createElement('div');
    row.className='slot';
    row.innerHTML='<span class="number">0'+i+'</span><div><strong>Target '+i+'</strong><span class="mono"></span></div><button>Select</button>';
    row.querySelector('button').onclick=()=>command(value(0)===i?'DESELECT':'SELECT '+i);
    byId('slots').append(row);
    return row;
  });
  const actions=document.querySelectorAll('[data-c]');
  function draw(){
    const slot=value(0), active=value(1), gone=value(6), queued=value(2);
    byId('owner').textContent=slot?'Target '+slot:'No selection';
    byId('session').textContent=gone?'CLIENT LOST':active?'SWD ACTIVE':'PINS RELEASED';
    byId('active').textContent=gone?'Stale':active?'Active':'Idle';
    byId('count').textContent=queued;
    byId('discard').textContent=value(3);
    byId('epoch').textContent=value(4);
    slots.forEach((row,i)=>{
      const selected=i+1===slot;
      row.classList.toggle('selected',selected);
      document.querySelectorAll('.paths path')[i].classList.toggle('lit',selected);
      row.querySelector('button').textContent=selected?'Deselect':'Select';
      row.querySelector('button').setAttribute('aria-label',(selected?'Deselect':'Select')+' target '+(i+1));
      const gp=[2,6,10][i];
      row.querySelector('.mono').textContent=((value(13)&(1<<i))?'GP'+gp+'/'+(gp+1):'POWER OFF')+' · '+value(7+i)+(value(7+i)===1?' write':' writes')+' · '+value(10+i)+(value(10+i)===1?' reset':' resets');
    });
    const enabled=[slot&&!active,active&&!gone&&queued<7,active&&!gone,active&&!gone,slot||active,true];
    actions.forEach((b,i)=>b.disabled=!enabled[i]);
    byId('guide').textContent=gone?'The old session still owns this slot. Try another target, then force release.':
      active?(queued?'Drop the client to strand the write, or finish to apply it.':'Queue a write to see what happens if the client disappears.'):
      slot?'Start debugging to lock the selection.':'Select a target to route the debug connection.';
  }
  const {note} = ProbeSound;
  // Only powered targets sound. A selected target takes the foreground.
  // Active SWD adds a fifth, deferred writes add pulses and loss falls away.
  function score(result='',lastWrites=0,stale=value(3)){
    const slot=value(0), part=[];
    [50,54,57].forEach((key,i)=>{
      if(!(value(13)&(1<<i)))return;
      const lead=slot===i+1, t=i*.14;
      part.push(note(key,t,.46,!slot||lead?1:.32));
      if(lead&&value(1))part.push(note(key+7,t+.07,.4,.7));
      if(lead)for(let k=0;k<value(2);k++)part.push(note(key+12,.48+k*.105,.15,.65));
    });
    const writes=value(7)+value(8)+value(9)-lastWrites;
    if(writes>0)part.push(note(74,.49,.42));
    if(value(6)||value(3)>stale||result.startsWith('ERR'))
      part.push(note(52,.41,.15),note(50,.55,.3));
    return part;
  }
  const sound=ProbeSound.mount(document,()=>score('',value(7)+value(8)+value(9)));
  function command(text,listen=true){
    const writes=value(7)+value(8)+value(9), stale=value(3), result=run(text);
    append(text,result);
    draw();
    if(listen)sound.play(()=>score(result,writes,stale));
  }
  actions.forEach(b=>b.onclick=()=>command(b.dataset.c));
  byId('terminal').onsubmit=e=>{
    e.preventDefault();
    const text=byId('line').value.trim().toUpperCase();
    if(text) command(text);
    byId('line').value='';
  };
  byId('clear').onclick=()=>log.replaceChildren();
  byId('restart').onclick=()=>location.reload();
  byId('engine').textContent='WASM ready';
  command('STATUS',false);
}).catch(error=>{byId('engine').textContent='WASM failed';append('START','ERR '+error);});
