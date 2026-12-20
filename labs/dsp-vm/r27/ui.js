"use strict";
const fields = __FIELDS__;
const col = Object.fromEntries(fields.map((key,i)=>[key,i]));
const demonstration = __EDITS__;
const total=576000, rate=48000, rowSize=fields.length;
const $=id=>document.getElementById(id);
const notes=["C","C♯","D","E♭","E","F","F♯","G","A♭","A","B♭","B"];
function pitch(key){return key?notes[key%12]+(Math.floor(key/12)-1):"Off"}
const sourceNames=["Off","Drum envelope","Bass envelope","Bell · 1 kHz"];
const sources=[null,"drumEnv","bassEnv","bell"];
const destinations=["Filter","Reverb send","Tremolo"];
const readNames=["filterIn","sendIn","tremoloIn"];
const actualNames=["cutoff","send","gain"];
const data=new Int16Array(total*rowSize);
const wavePeak=new Int16Array(Math.ceil(total/96));
const at=(n,field)=>data[rowSize*n+col[field]];
const initial=demonstration[0].slice(1);
let settings=initial.slice(), historyRows=[], attacks=[], end=0, head=288124, state="loading", vm;
let started=0, startFrame=0, handle=0, player;
function select(values,label){
  return '<select aria-label="'+label+'">'+values.map(([k,v])=>'<option value="'+k+'">'+v+'</option>').join("")+'</select>';
}
const cards=destinations.map((name,i)=>{
  const panel=document.createElement("article");
  const mode=select([[1,"Audio rate"],[32,"Hold 32"],[48,"Hold 48"],[64,"Hold 64"]],name+" rate");
  const source=select(sourceNames.map((x,j)=>[j,x]),name+" source");
  panel.innerHTML='<div class="flex"><h2>'+name+'</h2><output></output></div><div class="field">'+source+mode+'</div>'+
    '<canvas class="scope" aria-label="'+name+' source and read"></canvas><div class="flex tiny"><span class="signal"></span><span class="value"></span></div>'+
    '<label class="depth">Depth<input type="range" min="0" max="127" aria-label="'+name+' depth"><span class="num"></span></label>';
  $("routes").append(panel);
  const [src,width]=panel.querySelectorAll("select"), depth=panel.querySelector("input");
  for(const [index,el] of [src,depth,width].entries()){
    el.addEventListener("input",()=>{
      settings[3*i+index]=+el.value;
      panel.querySelector(".num").textContent=depth.value;
      if(index!==1 || state==="running" || state==="paused") edited();
    });
  }
  depth.addEventListener("change",()=>{if(state==="preview"||state==="complete") edited()});
  return {src,width,depth,canvas:panel.querySelector("canvas"),value:panel.querySelector(".value"),
    source:panel.querySelector(".signal"),number:panel.querySelector(".num"),output:panel.querySelector("output"),
    color:getComputedStyle(panel).getPropertyValue("--accent")};
});
for(const k of [0,...Array.from({length:25},(_,i)=>48+i)]) $("key").add(new Option(k?pitch(k):"Release",k));
function sync(p){
  cards.forEach((card,i)=>{
    card.src.value=p[3*i];
    card.depth.value=card.number.textContent=p[3*i+1];
    card.width.value=p[3*i+2];
  });
  $("key").value=p[9]; $("hits").value=p[10];
}
function routeAt(n){
  let i=historyRows.length-1;
  while(i>0 && historyRows[i].at>n) --i;
  return historyRows[i].patch;
}
function apply(){
  if(vm._patch_take(...settings)!==end) throw Error("The VM refused a mapping");
  const last=historyRows.at(-1);
  if(last && last.patch.every((v,i)=>v===settings[i])) return;
  if(last && last.at===end) historyRows.pop();
  historyRows.push({at:end,patch:settings.slice()});
  $("historyTitle").textContent="Patch history · "+(historyRows.length-1)+" edits";
  if($("history").open) log();
}
function log(){
  $("log").replaceChildren();
  historyRows.forEach(({at:f,patch:p})=>{
    const button=document.createElement("button");
    button.textContent=f.toLocaleString("en-US")+"  ·  "+destinations.map((d,i)=>d+" ← "+sourceNames[p[3*i]]+
      " / "+p[3*i+1]+" / "+(p[3*i+2]===1?"audio":p[3*i+2])).join("    ·    ")+"    ·    "+pitch(p[9])+" on "+sourceNames[p[10]];
    button.onclick=()=>inspect(f);
    $("log").append(button);
  });
}
function begin(){
  player?.clear();
  cancelAnimationFrame(handle);
  if(vm._reset_take(0,1)!==rowSize) throw Error("Incompatible trace");
  end=0; attacks=[]; historyRows=[]; wavePeak.fill(0);
  apply();
}
function advance(until){
  while(end<until){
    const n=Math.min(64,until-end);
    const ptr=vm._pull_take(n);
    if(!ptr) throw Error("The DSP stopped at frame "+end);
    data.set(vm.HEAP16.subarray(ptr/2,ptr/2+n*rowSize),end*rowSize);
    for(let i=end;i<end+n;++i){
      const offset=rowSize*i;
      if(data[offset+col.on]) attacks.push(i);
      const k=Math.floor(i/96);
      wavePeak[k]=Math.max(wavePeak[k],Math.abs(data[offset+col.left]),Math.abs(data[offset+col.right]));
    }
    end+=n;
  }
}
function controls(){
  const moving=state==="running"||state==="paused";
  $("state").textContent=({preview:"Preview",running:"Running · silent",paused:"Paused",complete:"Take complete"})[state];
  $("run").textContent=state==="running"?"Ⅱ Pause":state==="paused"?"▶ Resume":player?"Run silently":"▶ Run take";
  $("run").disabled=false;
  $("finish").disabled=!moving;
  $("demo").disabled=moving;
  $("wav").disabled=end!==total;
  player?.enable(end===total);
  $("trace").disabled=!end;
  $("info").textContent=moving?"Edit a cable now. Each change starts at the next unrendered frame.":
    player?"Listen to this take or run silently to edit the cables. Save a WAV before making new edits.":
    state==="preview"?"Run silently and adjust any cable. Save a stereo WAV to keep the take.":
    "Save your WAV before editing again. Any change starts a fresh preview.";
}
function preview(){
  begin();
  advance(total);
  state="preview";
  controls(); paint();
}
function edited(){
  if(!vm) return;
  if(state==="running" || state==="paused"){
    apply();
    head=Math.max(0,end-1);
    if(state==="paused") paint();
  } else preview();
}
function update(now){
  if(state!=="running") return;
  const target=Math.min(total,startFrame+Math.max(1,Math.floor((now-started)*rate/1000)));
  advance(target); head=end-1;
  if(end===total){ state="complete"; controls() }
  else handle=requestAnimationFrame(update);
  paint();
}
function pause(){
  cancelAnimationFrame(handle);
  state="paused"; controls();
}
$("run").onclick=()=>{
  if(state==="running"){pause(); return}
  if(state!=="paused") begin();
  startFrame=end; started=performance.now(); state="running";
  update(started); controls();
};
$("finish").onclick=()=>{
  cancelAnimationFrame(handle);
  advance(total); state="complete"; controls(); paint();
};
$("reset").onclick=()=>{settings=initial.slice(); sync(settings); head=288124; preview()};
$("demo").onclick=()=>{
  settings=initial.slice(); begin();
  for(const [f,...p] of demonstration.slice(1)){
    advance(f); settings=p; apply();
  }
  advance(total); head=demonstration[1][0]; state="complete";
  controls(); paint(); $("history").open=true; log();
};
$("history").ontoggle=log;
$("hits").onchange=()=>{settings[10]=+$("hits").value;edited()};
$("key").onchange=()=>{settings[9]=+$("key").value;edited()};
$("swap").onclick=()=>{
  [settings[0],settings[3]]=[settings[3],settings[0]];
  sync(settings); edited();
};
for(const [id,width] of [["fast",1],["slow",48]]) $(id).onclick=()=>{
  settings[2]=settings[5]=settings[8]=width;sync(settings);edited();
};
function inspect(n){
  if(!end) return;
  if(state==="running") pause();
  head=Math.max(0,Math.min(end-1,Math.floor(n)));
  player?.seek(head);
  paint();
}
$("position").oninput=e=>inspect(+e.target.value);
$("prev").onclick=()=>inspect(head-1);
$("next").onclick=()=>inspect(head+1);
$("frame").onchange=e=>inspect(+e.target.value);
$("jump").onchange=e=>{if(e.target.value)inspect(+e.target.value);e.target.value=""};
$("zoom").onchange=()=>paint();
$("timeline").onpointerdown=e=>{
  e.target.setPointerCapture(e.pointerId);
  inspect(e.offsetX/e.target.clientWidth*total);
};
$("timeline").onpointermove=e=>{if(e.target.hasPointerCapture(e.pointerId)) inspect(e.offsetX/e.target.clientWidth*total)};
document.addEventListener("visibilitychange",()=>{if(document.hidden && state==="running") pause()});
function canvas(element){
  const w=element.clientWidth,h=element.clientHeight,dpr=Math.min(window.devicePixelRatio||1,2);
  if(element.width!==Math.round(w*dpr)||element.height!==Math.round(h*dpr)){
    element.width=Math.round(w*dpr);element.height=Math.round(h*dpr);
  }
  const ctx=element.getContext("2d");
  ctx.setTransform(dpr,0,0,dpr,0,0);ctx.clearRect(0,0,w,h);
  return [ctx,w,h];
}
function overview(){
  const [c,w,h]=canvas($("timeline"));
  c.font="11px monospace";c.fillStyle="#11161b";c.fillRect(0,0,w,h);
  for(let i=0;i<5;i++){
    const x=Math.floor(w*i/5);
    c.fillStyle="#313941";c.fillRect(x,0,1,h);
    c.fillStyle="#b3bfc9";c.fillText(i===4?"Spill":String(i+1),x+6,13);
  }
  const play=head*w/total;
  const center=(h+16)/2;
  for(let x=0;x<w;x++){
    let peak=0;
    for(let k=Math.floor(x*wavePeak.length/w);k<Math.ceil((x+1)*wavePeak.length/w);k++)
      peak=Math.max(peak,wavePeak[k]);
    const v=Math.max(.5,Math.min(1,peak/16800)*(h-23)/2);
    c.fillStyle=x<play?"#80edc1":"#497969";c.fillRect(x,center-v,1,2*v);
  }
  c.fillStyle="#ffaf7c";for(const n of attacks) c.fillRect(Math.floor(n*w/total),h-6,2,6);
  c.fillStyle="#b7acff";for(const m of historyRows.slice(1)) c.fillRect(Math.floor(m.at*w/total),1,3,14);
  c.fillStyle="#fff";c.fillRect(play,0,1.3,h);c.fillRect(play-3,0,7,5);
}
function range(){
  const span=Math.min(end,+$("zoom").value);
  const start=Math.max(0,Math.min(head-Math.floor(span/2),end-span));
  return [start,start+span];
}
function scope(card,i,p){
  const [c,w,h]=canvas(card.canvas), [from,to]=range();
  const x=n=>(n-from)*(w-1)/Math.max(1,to-from-1);
  c.fillStyle="#27313a";
  for(let j=1;j<8;j++) c.fillRect(w*j/8,0,1,h);
  for(let j=1;j<4;j++) c.fillRect(0,h*j/4,w,1);
  const src=p[i*3],period=p[i*3+2], channel=readNames[i];
  const bipolar=src===3 || historyRows.some(m=>m.patch[i*3]===3 && m.at>=from && m.at<to) || routeAt(from)[i*3]===3;
  const y=v=>bipolar?h/2-(h-10)*v/65536:h-5-(h-10)*v/32768;
  function line(sample,color,dash){
    c.strokeStyle=color;c.lineWidth=dash?1.5:2;c.setLineDash(dash?[3,3]:[]);
    c.beginPath();
    for(let n=from;n<to;++n) c.lineTo(x(n),y(sample(n)));
    c.stroke();
  }
  line(n=>at(n,channel),card.color,false);
  line(n=>{
    const source=routeAt(n)[i*3];
    return source?at(n,sources[source]):0;
  },"#e1e6f290",true);
  c.setLineDash([]);c.fillStyle="#ffffff70";c.fillRect(x(head),0,1,h);
  c.fillStyle=card.color;c.beginPath();c.arc(x(head),y(at(head,channel)),3.6,0,Math.PI*2);c.fill();
  card.source.textContent=src?"Read "+at(head,channel):"Disconnected";
  card.value.textContent=src?"f "+(head-head%period).toLocaleString("en-US"):"—";
  card.output.textContent=i? (at(head,actualNames[i])*100/32768).toFixed(1)+"%":"α "+(at(head,"cutoff")/32768).toFixed(3);
}
function paint(){
  if(!end)return;
  const p=routeAt(head);
  if(state==="complete" && head<end) {
    settings=p.slice();sync(settings);
  }
  $("time").textContent=(head/rate).toFixed(3)+" / 12 s";
  $("counter").textContent=attacks.length+" notes · "+vm._clipped()+" clips";
  $("position").max=end-1; $("position").value=head;
  if(document.activeElement!==$("frame")) $("frame").value=head;
  const pan=at(head,"pan");
  $("sweep").textContent="Colour "+(at(head,"colour")/100).toFixed(1)+"% · Echo "+(at(head,"feedback")/100).toFixed(1)+"% · "+(pan?Math.round(Math.abs(pan)/100)+"% "+(pan<0?"L":"R"):"Centre");
  overview();cards.forEach((card,i)=>scope(card,i,p));
  const held=p[9], note=at(head,"note"), played=attacks.filter(n=>n<=head).length;
  $("notes").innerHTML=[0,7,10,14,12,7,3,10].map((delta,j)=>
    '<b style="height:'+(28+delta*2)+'px" class="'+(note && (played-1)%8===j?"now":"")+'">'+(held?pitch(held+delta):"–")+'</b>').join("");
  $("arpStatus").innerHTML="<strong>"+(note?pitch(note):"Rest")+"</strong> · hit "+played+" · "+sourceNames[p[10]]+"<br>Detector "+at(head,"triggerIn")+" · "+(at(head,"edge")?"Rising edge":"Threshold 7500");
}
window.addEventListener("resize",paint);
function download(name,mime,contents){
  const a=document.createElement("a");
  a.href=URL.createObjectURL(new Blob([contents],{type:mime}));
  a.download=name; a.click(); setTimeout(()=>URL.revokeObjectURL(a.href),30000);
}
function waveBytes(){
  const bytes=new ArrayBuffer(44+4*total), view=new DataView(bytes);
  const u32=(i,v)=>view.setUint32(i,v,true),u16=(i,v)=>view.setUint16(i,v,true);
  function tag(i,s){for(const ch of s) view.setUint8(i++,ch.charCodeAt(0))}
  tag(0,"RIFF");u32(4,bytes.byteLength-8);tag(8,"WAVEfmt ");u32(16,16);
  u16(20,1);u16(22,2);u32(24,rate);u32(28,rate*4);u16(32,4);u16(34,16);
  tag(36,"data");u32(40,total*4);
  for(let i=0;i<total;++i){
    u16(44+4*i,at(i,"left"));u16(46+4*i,at(i,"right"));
  }
  return bytes;
}
$("wav").onclick=()=>{
  if(end===total) download("Undertow.wav","audio/wav",waveBytes());
};
$("trace").onclick=()=>{
  const [start,limit]=range();
  const names=["frame",...fields,"filterSource","filterDepth","filterFrom","sendSource","sendDepth","sendFrom","tremoloSource","tremoloDepth","tremoloFrom","root","trigger"];
  const lines=[names.join(",")];
  for(let i=start;i<limit;++i){
    const p=routeAt(i), values=[i,...data.subarray(rowSize*i,rowSize*(i+1))];
    for(let j=0;j<9;j+=3) values.push(sourceNames[p[j]],p[j+1],p[j]?i-i%p[j+2]:"");
    values.push(p[9],sourceNames[p[10]]);
    lines.push(values.join(","));
  }
  download("Undertow-"+start+".csv","text/csv",lines.join("\n")+"\n");
};
sync(settings);
Undertow().then(module=>{vm=module;preview()}).catch(error=>{
  $("state").textContent="Unable to prepare the DSP. "+error.message;
});
