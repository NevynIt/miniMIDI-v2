(function(runs){
 const root=document.querySelector('#r278'), select=root.querySelector('select'), slider=root.querySelector('input');
 function draw(){
  const r=runs[select.selectedIndex], i=+slider.value, back=i-32*r.A.diag[10];
  const points=(side,scale,base)=>Array.from({length:256},(_,j)=>[j*3,base-r.A.pcm[j*2+side]*scale].join(',')).join(' ');
  root.querySelector('svg').innerHTML=`<polyline fill="none" stroke="#cafa81" stroke-width="2" points="${points(1,.22,57)}"/><polyline fill="none" stroke="#8fd3ff" stroke-width="2" points="${points(0,.002,75)}"/><path stroke="white" d="M${3*i} 0v132"/>`;
  root.querySelector('[role=status]').textContent=`Frame ${i} · ${back<0?'Priming':'Sent at '+back} · Left ${r.A.pcm[2*i+1]} · Right ${r.A.pcm[2*i]}`;
  root.querySelector('.timing').textContent=`Peak service per block · Alpha ${(r.A.diag[7]/144).toFixed(2)} µs · Charlie ${(r.C.diag[7]/125).toFixed(2)} µs · Polling wait excluded`;
 }
 root.addEventListener('input',draw);
 draw();
})
