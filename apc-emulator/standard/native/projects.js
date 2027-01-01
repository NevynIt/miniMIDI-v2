// Files are local to the browser. The hosted projects are the two bundled examples.
import {fromHex,hex} from './protocol.js';
import {validateProject} from './link-project.js';
async function asset(path){
  const res=await fetch(new URL(path,import.meta.url));
  if(!res.ok)throw Error('Missing local asset '+path);
  return res;
}
export async function example(key) {
  if(key==='instrument')return (await asset('../usb/project.json')).json();
  if(!['gain','song'].includes(key)) throw Error('Unknown example.');
  const project=await (await asset(key+'/project.json')).json();
  project.files=Object.fromEntries(await Promise.all(project.files.map(async name=>
    [name,await (await asset(key+'/'+name)).text()])));
  project.base=0x20010000;
  project.mounts=[];
  if(key==='song')for(const path of ['song.bin','sample.pcm'])
    project.mounts.push(hex(new Uint8Array(await (await asset(key+'/'+path)).arrayBuffer())));
  return project;
}
export function files(project){
  if(!Array.isArray(project.mounts)||project.mounts.length>2||
     project.mounts.some(b=>typeof b!=='string'||b.length>4096)) throw Error('Choose at most two files of 2 KiB each.');
  return project.mounts.map(fromHex);
}
export function check(project,target){
  if(typeof project?.name!=='string'||!project.name.trim()||project.name.length>96) throw Error('Enter a project name of 1–96 characters.');
  files(project);
  validateProject(project,target);
  if(!project.pool&&project.destination!==undefined)validateProject({...project,base:project.destination},target);
}
export function compile(project,target){
  return new Promise((resolve,reject)=>{
    const worker=new Worker(new URL('worker.js',import.meta.url),{type:'module'});
    function done(result){
      clearTimeout(timer);
      worker.terminate();
      if(result.ok)resolve(result);else reject(Error(result.error));
    }
    const timer=setTimeout(()=>done({error:'Build timed out after 90 seconds.'}),90000);
    worker.onerror=e=>done({error:e.message||'Unable to start compiler.'});
    worker.onmessage=e=>done(e.data);
    worker.postMessage({project,target});
  });
}
