const el=id=>document.getElementById(id);
const modes={T:['Dedicated TDM','tdm','A · GP4 to B and C'],U:['UART','uart','PC · Probe to B at 115,200 baud'],I:['I²C','i2c','A · GP2/3 at 100 kHz']};
const time=t=>t>=1000?(t/1000).toFixed(3)+' s':t.toFixed(2)+' ms';
const total=r=>r.sendMs[0]+r.sendMs[1];
fetch('results/r44.json').then(r=>r.json()).then(data=>{
  let active='T';
  for(const [key,[name,,line]] of Object.entries(modes)){
    const run=data.modes[key];
    const btn=document.createElement('button');
    btn.id='pick'+key;
    btn.textContent=name;
    const value=document.createElement('strong');
    value.style.display='block';
    value.textContent=(total(run)/1000).toFixed(2)+' s';
    btn.append(value);
    const desc=document.createElement('span');
    desc.textContent=line;
    btn.append(desc);
    btn.onclick=()=>{active=key;show()};
    el('boards').append(btn);
  }
  function show(){
    for(const key of Object.keys(modes))el('pick'+key).setAttribute('aria-pressed',String(key===active));
    const [name,route]=modes[active];
    const run=data.modes[active];
    const approval=t=>':activate B 50447350C057631C sampler '+active+' '+t+' '+data.sha256;
    const steps=[
      ['Select the worker and image',"mm.update('B','sampler','"+route+"')",'A showed the target UID, image and digest. B accepted the offer. An early activation was refused.',null],
      ['Send the first 352 sectors',active==='U'?'UART · sectors 000–351':':sector 000 … :sector 351','B programmed and read back 1,441,792 bytes. Four sectors remained.',run.sendMs[0]],
      ['Interrupt the transfer',':reset','B returned to the original voice. The next sector was refused.',run.bootMs[0]],
      ['Verify the saved prefix',':resume','B checked all 352 saved sectors against the expected SHA-256 prefix digest.',run.resumeMs],
      ['Finish the transfer',active==='U'?'UART · sectors 352–355':':sector 352 … :sector 355','B accepted the last four sectors.',run.sendMs[1]],
      ['Check the entire image',':verify','Verification did not launch the image. Lua could not approve it, and the terminal refused an incorrect approval.',run.hashMs[0]],
      ['Try a deliberately stalled boot',approval('F'),'Local terminal approval started a trial. The application stalled at entry. The watchdog returned B to its original voice.',run.bootMs[1]],
      ['Recheck the same bytes',':verify','No second transfer. B rechecked the complete image before another approval.',run.hashMs[1]],
      ['Approve a healthy trial',approval('G'),'The sampler checked both digital mixes before it confirmed itself.',run.bootMs[2]],
      ['Restart the confirmed sampler',':reset   →   :mix48   →   :mix60','B reported confirmation again. Both digital checksums matched, 6b8e2237 and 604f4e8d.',run.bootMs[3]]
    ];
    const i=Number(el('stage').value);
    const [title,cmd,body,ms]=steps[i];
    el('source').textContent=name+' · '+run.witness+' witness replies';
    el('heading').textContent=title;
    el('command').textContent=cmd;
    el('narrative').textContent=body;
    el('position').textContent='Step '+(i+1)+' of '+steps.length;
    el('elapsed').textContent=ms===null?'Lua request':time(ms);
    const prior={T:'R42',U:'R73',I:'R41'}[active];
    el('baseline').textContent='Same image in '+prior+' · '+(run.priorMs/1000).toFixed(2)+' s. This run · '+(total(run)/1000).toFixed(2)+' s. '+run.retries+' automatic data retries.';
    const n=Number(el('sector').value);
    el('sectorLabel').textContent='Sector '+(n-1)+' · '+time(run.sectorMs[n-1]);
    el('bar').firstElementChild.style.width=(100*n/356)+'%';
    el('checkpoint').textContent=(n*4096).toLocaleString('en-US')+' bytes accepted. '+(n===352?'B restarted here.':n<352?'Before the restart.':'After the prefix check.');
  }
  for(const input of [el('stage'),el('sector')]){input.oninput=show;input.disabled=false}
  el('memory').textContent='One shared build uses '+data.linked.flash.toLocaleString('en-US')+' linked flash bytes and '+data.linked.ram.toLocaleString('en-US')+' static RAM bytes per board, plus an 8 KiB configured stack. Peak Lua allocation observed in the settings test was '+data.peak.toLocaleString('en-US')+' bytes. The interpreter closes before transfer.';
  el('digest').textContent='R41 sampler SHA-256 · '+data.sha256;
  show();
}).catch(()=>el('source').textContent='Recording unavailable');
