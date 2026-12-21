// Only the hosted edition offers sound. Reuse the current take's WAV export.
// The visual transport and the VM never wait on a sound device.
player=(()=>{
  const button=document.createElement("button");
  button.id="listen";
  button.disabled=true;
  button.textContent="▶ Listen";
  $("state").before(button);
  let audio, tick, url;

  function follow(){
    if(!audio) return;
    head=Math.min(total-1,Math.floor(audio.currentTime*rate));
    paint();
    if(!audio.paused) tick=requestAnimationFrame(follow);
  }
  function clear(){
    if(audio){
      cancelAnimationFrame(tick);
      audio.pause();
      audio.onended=audio.onerror=audio.onpause=null;
      audio=null;
      URL.revokeObjectURL(url);
    }
    button.textContent="▶ Listen";
  }
  button.onclick=async ()=>{
    if(audio && !audio.paused){audio.pause();return}
    if(!audio){
      url=URL.createObjectURL(new Blob([waveBytes()],{type:"audio/wav"}));
      audio=labSound.media(new Audio(url));
      audio.onpause=()=>{
        cancelAnimationFrame(tick);
        button.textContent="▶ Resume";
      };
      audio.onended=()=>{head=total-1;paint();clear()};
      audio.onerror=()=>{
        clear();
        $("info").textContent="Unable to play here. Download the WAV to hear your take.";
      };
    }
    const current=audio;
    try {
      await current.play();
      if(current!==audio || current.paused) return;
      button.textContent="Ⅱ Pause";
      follow();
    } catch {
      if(current===audio) current.onerror();
    }
  };
  window.addEventListener("pagehide",clear);
  return {
    clear,
    enable(ready){button.disabled=!ready},
    seek(frame){if(audio) audio.currentTime=frame/rate}
  };
})();
