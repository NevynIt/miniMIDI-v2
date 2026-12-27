(function(takes){
 const root=document.querySelector('#r280');
 const [variant,part]=root.querySelectorAll('select');
 const [play,stop]=root.querySelectorAll('button');
 let samples;
 function draw(){
   sound.stop(play);
   const v=variant.selectedIndex, row=takes[part.selectedIndex];
   samples=row.A.pcm.slice(v*256,v*256+256);
   root.querySelector('polyline').setAttribute('points',samples.map((x,i)=>[i*3,80-x/100].join(',')).join(' '));
   const peak=Math.max(...samples.map(Math.abs));
   root.querySelector('[role=status]').textContent=
     'Peak '+peak+' · '+row.A.diag[2]+' tag errors · '+row.A.diag[5]+' µs run · '+row.C.diag[10]+' µs longest render';
 }
 variant.onchange=part.onchange=draw;
 play.onclick=()=>sound.play(play,()=>Float32Array.from({length:48000},(_,i)=>
   samples[i%256]/32768*Math.min(1,i/480,(47999-i)/480)));
 stop.onclick=()=>sound.stop(play);
 draw();
})
