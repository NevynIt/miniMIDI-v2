(function(trace){
  const root=document.querySelector('#r237');
  const range=root.querySelector('input');
  function draw(){
    const k=range.valueAsNumber;
    root.querySelector('output').value=k;
    const rows=trace.filter(r=>+r[1]===k);
    root.querySelector('.takes').innerHTML=rows.map(([mode,t,a,pcm,n,v,rev])=>
      `<div><strong>${+mode?'With skew':'Clean'} · ${+a<0?'Priming':'Arrival '+a}</strong>
      <p>PCM ${pcm}</p><p>${+rev?'MIDI '+n+' · Value '+v+' · v'+rev:'No MIDI or bank update'}</p></div>`).join('');
    const wait=k-Number(rows[1][2]);
    root.querySelector('[role=status]').textContent=k<2?'The receiver is filling its ring.':
      wait<0?'One block late. The receiver leaves a gap. Step to 13 to see the next packet play on time.':
      wait===0?'The packet arrived just before the read. All three payloads match.':
      'The receiver staged the packet for '+wait+' blocks. Both copies play at block '+k+'.';
  }
  root.querySelectorAll('button').forEach((b,i)=>b.onclick=()=>{range.value=[6,9,12,13][i];draw();});
  range.oninput=draw;
  draw();
})
