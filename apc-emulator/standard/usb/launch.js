// Send one build to a new, same-origin simulator tab. Nothing is stored.
function playApcBuild(bin,url){
  const key=Array.from(crypto.getRandomValues(new Uint32Array(4)),x=>x.toString(16)).join('-');
  const channel=new BroadcastChannel('apc-'+key);
  const timeout=setTimeout(()=>channel.close(),30000);
  channel.onmessage=({data})=>{
    if(data!=='ready')return;
    channel.postMessage(new Uint8Array(bin));
    clearTimeout(timeout);
    channel.close();
  };
  window.open(url+'#build='+key,'_blank','noopener');
}
