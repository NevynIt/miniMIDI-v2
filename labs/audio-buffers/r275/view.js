(function(records){
 const root=document.querySelector('#r275');
 const [peer,bank,priority]=root.querySelectorAll('select');
 const [bulk,irq,slider]=root.querySelectorAll('input');
 const plot=root.querySelector('svg');
 function draw(){
   bank.disabled=priority.disabled=!bulk.checked;
   const record=records[peer.selectedIndex*4+bank.selectedIndex];
   const mode=(bulk.checked?2+priority.selectedIndex*2:0)+Number(irq.checked);
   const job=record.rows[mode], span=record.span[mode], k=slider.valueAsNumber-1;
   plot.innerHTML=span.map((x,i)=>{
     const h=x/120, j=job[i]/120;
     return `<rect x="${20*i+2}" y="${150-h}" width="16" height="${h}" fill="#91bdd8"/>
       <rect x="${20*i+2}" y="${150-j}" width="16" height="${j}" fill="#cafa81"/>
       ${i===k?`<rect x="${20*i+1}" y="1" width="18" height="148" fill="none" stroke="white"/>`:''}`;
   }).join('');
   root.querySelector('[role=status]').textContent=
     `Call ${Math.min(...job)}–${Math.max(...job)} cycles · Through completion ${Math.min(...span)}–${Math.max(...span)} · IRQ outstanding ${record.info[8+mode]} / 32`;
   root.querySelector('.sample').textContent=
     `Trial ${k+1} · Call ${job[k]} cycles (${(job[k]/144).toFixed(2)} µs) · Through completion ${span[k]} cycles (${(span[k]/144).toFixed(2)} µs)`;
 }
 root.addEventListener('input',draw);
 draw();
})
