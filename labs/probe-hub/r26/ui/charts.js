function plot(id) {
  const box=$(id), width=box.clientWidth, height=box.clientHeight;
  const scale=Math.min(3,window.devicePixelRatio || 1);
  if (box.width!==Math.round(width*scale) || box.height!==Math.round(height*scale)) {
    box.width=Math.round(width*scale);
    box.height=Math.round(height*scale);
  }
  const c=box.getContext('2d');
  c.setTransform(scale,0,0,scale,0,0);
  c.clearRect(0,0,width,height);
  c.lineWidth=1;
  c.lineJoin='round';
  c.font='11px "Liberation Mono", monospace';
  function line(x1,y1,x2,y2,ink) {
    c.strokeStyle=ink;
    c.beginPath();c.moveTo(x1,y1);c.lineTo(x2,y2);c.stroke();
  }
  function text(str,x,y,ink,align='left') {
    c.fillStyle=ink;c.textAlign=align;c.fillText(str,x,y);
  }
  return {c,width,height,line,text};
}
const edges = w => [w<460?49:53, w-(w<460?13:20)];
function drawWave() {
  if(!data) return;
  const {c,width:w,height:h,line,text}=plot('wave');
  const {n,first,frame,lane}=state;
  const {p,events,stats}=data;
  const selected=p[frame-first];
  const [left,right]=edges(w);
  const mid=(left+right)/2, top=30, bottom=h-106, zero=(top+bottom)/2;
  const a=bottom+35, b=h-26;
  const time=i=>left+i*(right-left)/(n-1);
  const idx=frame-first;
  const cx=time(idx);
  const tick='#a3bfca', grid='#223e48', fine='#1a3641';
  const dim=w<480;
  let peak=Math.max(stats[1],stats[5]);
  if(mode==='diff') peak=p.reduce((m,s)=>Math.max(m,Math.abs(s.wet-s.dry)),0);
  const full=Math.min(65536,Math.max(2048,2**Math.ceil(Math.log2(peak||32768))));
  const y=v=>zero-(v/full)*(zero-top);
  const control=v=>b-(v+(lane?10000:0))*(b-a)/(lane?20000:4800);
  for(let i=0;i<=8;i++) {
    const x=left+(right-left)*i/8;
    line(x,top,x,bottom,i%2?fine:grid);
    line(x,a,x,b,i%2?fine:grid);
    if(!(i%(dim?4:2))) text(first+Math.round(i*(n-1)/8),x,h-7,tick,i===8?'right':i===0?'left':'center');
  }
  for(const [fy,title] of [[top,'+'+full],[zero,'0'],[bottom,'−'+full]]) {
    line(left,fy,right,fy,fy===zero?'#40606a':grid);
    text(title,left-7,fy+4,tick,'right');
  }
  line(left,top+(zero-top)/2,right,top+(zero-top)/2,fine);
  line(left,zero+(bottom-zero)/2,right,zero+(bottom-zero)/2,fine);
  line(left,a,right,a,grid);line(left,b,right,b,grid);
  if(lane) line(left,(a+b)/2,right,(a+b)/2,grid);
  text(lane?'+100%':'48%',left-7,a+4,tick,'right');
  text(lane?'−100%':'0%',left-7,b+3,tick,'right');
  const ctrl=lane?'PAN':'COLOUR';
  text(ctrl,left,bottom+22,tints.control);
  c.setLineDash([4,3]);
  line(left+56,bottom+18,left+76,bottom+18,tick);
  c.setLineDash([]);
  text('Target '+(selected.goal/100).toFixed(1)+'%',left+81,bottom+22,tick);
  const readX=left+(dim?174:195);
  line(readX,bottom+18,readX+15,bottom+18,tints.control);
  text('Read',readX+20,bottom+22,tints.control);

  // Group simultaneous markers only on the drawing. Each row remains selectable.
  const groups=[];
  for(const e of events) {
    const last=groups[groups.length-1];
    if(last && last.frame===e.frame) last.count++;
    else groups.push({frame:e.frame,text:e.status===176?'CC'+e.key:tags[e.port],count:1});
  }
  let edge=left-1;
  const room=dim?90:135;
  for(const m of groups) {
    const x=time(m.frame-first);
    if(x>=edge && x<right-room) {
      const t=m.text+(m.count>1?' ×'+m.count:'');
      text(t,x+3,17,'#abc8d0');
      edge=x+12+c.measureText(t).width;
      c.setLineDash([3,5]);line(x,top,x,bottom,'#53717d');c.setLineDash([]);
    }
    line(x,21,x,26,'#aac8d1');
  }
  const over=selected.raw>32767||selected.raw< -32768;
  text(over?'Pre '+signed(selected.raw):'+'+(idx/48).toFixed(2)+' ms',right,17,over?tints.alert:tick,'right');
  for(let i=0;mode!=='dry'&&i<n;++i) {
    if(p[i].raw>32767||p[i].raw< -32768) {
      c.fillStyle=tints.alert;c.fillRect(time(i),p[i].raw>0?top-2:bottom-1,Math.max(1,(right-left)/(n-1)),3);
    }
  }
  function trace(f,ink,lw) {
    // All points, including one-frame transients between physical pixels.
    c.strokeStyle=ink;c.lineWidth=lw;c.beginPath();
    for(let i=0;i<n;i++) c.lineTo(time(i),f(p[i]));
    c.stroke(); c.lineWidth=1;
  }
  function dot(yPos,ink) {
    c.fillStyle=ink;c.strokeStyle='#0a1c24';c.lineWidth=1.3;
    c.beginPath();c.arc(cx,yPos,3.8,0,Math.PI*2);c.fill();c.stroke();c.lineWidth=1;
  }
  const wet=mode==='both'||mode==='wet',dry=mode==='both'||mode==='dry';
  if(wet) trace(s=>y(s.wet),tints.wet,1.35);
  if(dry) trace(s=>y(s.dry),tints.dry,1.45);
  if(mode==='diff') trace(s=>y(s.wet-s.dry),'#d0e7f4',1.45);
  c.setLineDash([4,3]);trace(s=>control(s.goal),'#adc1c9',1.2);c.setLineDash([]);
  trace(s=>control(s.value),tints.control,1.8);
  line(cx,top-5,cx,b+3,'rgba(217,243,250,.7)');
  if(wet) dot(y(selected.wet),tints.wet);
  if(dry) dot(y(selected.dry),tints.dry);
  if(mode==='diff') dot(y(selected.wet-selected.dry),'#d0e7f4');
  dot(control(selected.value),tints.control);
}
function spectrum() {
  if(!data) return;
  const {c,width:w,height:h,line,text}=plot('fft');
  const x0=33, x1=w-5, y0=10, y1=h-23;
  const bin=hzRate/state.n;
  const x=f=>x0+(x1-x0)*Math.log1p(f/50)/Math.log1p(24000/50);
  const y=d=>y0+(y1-y0)*clamp(-d,0,90)/90;
  const faint='#e3ecec', label='#56717a';
  for(const db of [0,-30,-60,-90]) {
    line(x0,y(db),x1,y(db),faint);
    text(db,x0-7,y(db)+3,label,'right');
  }
  for(const f of [0,100,1000,10000]) {
    line(x(f),y0,x(f),y1,faint);
    text(f>=1000?f/1000+'k':f,x(f),h-6,label,f===0?'left':'center');
  }
  for(const i of [1,0]) {
    const a=data.bins[i],ink=i?'#cd671a':'#008475';
    c.beginPath();
    for(let k=0;k<a.length;k++){
      const db=a[k]===0?-90:20*Math.log10(a[k]);
      c.lineTo(x(k*bin),y(db));
    }
    c.strokeStyle=ink;c.lineWidth=1.4;c.stroke();
    c.lineTo(x1,y1);c.lineTo(x0,y1);c.closePath();c.fillStyle=ink+'13';c.fill();
  }
  c.lineWidth=1;
  if(hot<0) {
    use('freqTitle','Peak bin');
    use('freqD',hz(data.stats[3]*bin));use('freqW',hz(data.stats[7]*bin));
  } else {
    let k=Math.round(Math.expm1(clamp((hot-x0)/(x1-x0),0,1)*Math.log1p(24000/50))*50/bin);
    line(x(k*bin),y0,x(k*bin),y1,'#577886');
    use('freqTitle',(k*bin).toFixed(1)+' Hz');
    use('freqD',dB(data.bins[0][k])+' dB');use('freqW',dB(data.bins[1][k])+' dB');
  }
}
