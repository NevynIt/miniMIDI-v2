'use strict';
// The same typed definitions drive the picker, coverage report and placement.
const RackLibrary=(()=>{
  const definitions=Object.values(RackModel.types);
  const roles=Object.entries(moduleRoles).flatMap(([name,keys])=>keys.split(' ').map(key=>{
    const [label,ins,outs]=moduleTypes[key];
    const matches=(a,b)=>Object.entries(a).every(([k,v])=>b[k]===v);
    const members=definitions.filter(d=>(d.kind||d.key)===key&&matches(ins,d.inputs)&&matches(outs,d.outputs));
    return {name,key,label,members};
  }));
  const categories=[...new Set(['Surfaces','Displays & lights',...definitions.map(t=>t.group)])];
  const typesFor=id=>definitions.filter(t=>t.inventory.split(' ').includes(id));
  function browser(){
    let mode='modules',query='',filter='';
    const E=escapeRack;
    function catalogue(report,settings){
      const moduleMode=mode==='modules';
      const count=roles.filter(r=>r.members.length).length;
      const tabs=[['modules','Rack modules',definitions.length],['services','Capabilities',Object.keys(FirmwareCatalogue).length],['media','Sample tools',MediaTools.length]];
      const groups=moduleMode?categories:[...new Set(Object.values(FirmwareCatalogue).map(x=>x.section))];
      const sections=moduleMode?[...groups,...Object.keys(moduleRoles)]:groups;
      const option=name=>`<option${filter===name?' selected':''}>${E(name)}</option>`;
      const group=`<select id="libraryGroup" aria-label="Filter inventory"><option value="">All groups</option>${sections.map(option).join('')}</select>`;
      return `<details class="rackLibrary" open><summary>Catalogue</summary>
        <div class="libraryTabs">${tabs.map(([k,label,n])=>`<button data-rack="catalogue:${k}" aria-pressed="${mode===k}">${label} · ${n}</button>`).join('')}</div>
        <div class="libraryFilters"><input type="search" id="librarySearch" aria-label="Search inventory" placeholder="Search name, role or ID" value="${E(query)}">${mode==='media'?'':group}</div>
        <div id="libraryResults">${results(report,settings)}</div>
        <details class="roleAudit"><summary>${count} / ${roles.length} routing roles · ${new Set(roles.map(r=>r.key)).size} module types</summary>
          ${Object.keys(moduleRoles).map(group=>`<p><b>${E(group)}</b> · ${roles.filter(r=>r.name===group).map(r=>r.members.length?E(r.label):'<strong>Missing '+E(r.label)+'</strong>').join(' · ')}</p>`).join('')}
        </details></details>`;
    }
    function results(report,settings){
      const matches=text=>query.trim().toLowerCase().split(/\s+/).every(word=>text.toLowerCase().includes(word));
      if(mode==='media'){
        const rows=MediaTools.filter(t=>matches(t.join(' ')));
        return `<p class="libraryNote">${rows.length} matches · Open a Pack and choose a scene or patch for the native player. The firmware also accepts individual clips and regions.</p>
          <button data-fw="samples" class="hot">Open sampler</button>
          <ul class="fw-media">${rows.map(([name,detail,scope])=>`<li><strong>${E(name)}</strong><span>${E(detail)}</span><b>${E(scope)}</b></li>`).join('')}</ul>`;
      }
      let total=0;
      const services=mode==='services';
      const groups=services?[...new Set(Object.values(FirmwareCatalogue).map(t=>t.section))]:categories;
      const rows=groups.map(name=>{
        let entries=[];
        if(services){
          for(const [id,d] of Object.entries(FirmwareCatalogue)){
            if(d.section!==name||filter&&filter!==name) continue;
            const modules=typesFor(id);
            if(!matches([id,d.title,name,...modules.map(t=>t.name)].join(' '))) continue;
            const added=settings.requests.includes(id),used=report.capabilities.includes(id);
            const refs=modules.length?'Rack references · '+modules.slice(0,3).map(t=>t.name).join(', ')+(modules.length>3?' +'+(modules.length-3):''):'Requirement only';
            const sampleLink=['M56','M57','M58','M75'].includes(id)?
              `<small><a class="nativeLink" href="${location.protocol==='file:'?'https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/':'native/'}#sampler">Open sampler ↗</a></small>`:'';
            entries.push(`<div class="libraryItem"><div><b>${id} · ${E(d.title)}</b>
              <small>${used?'Referenced by this rack · ':''}${E(refs)}</small>${sampleLink}</div>
              <button data-plan="request:${id}" aria-pressed="${added}" aria-label="${added?'Remove request':'Request'} ${id}">${added?'Requested':'+ Request'}</button></div>`);
          }
        }else for(const t of definitions){
          if(t.group!==name) continue;
          const refs=roles.filter(r=>r.members.includes(t));
          if(filter&&filter!==name&&!refs.some(r=>r.name===filter)) continue;
          const titles=t.inventory.split(' ').map(k=>FirmwareCatalogue[k]?.title);
          if(!matches([t.name,t.key,t.group,t.inventory,ArmStudy.engine(t),...titles,...refs.flatMap(r=>[r.label,r.name])].join(' '))) continue;
          const info=RackImageSizes[t.key]?.[settings.board];
          const ports=side=>Object.entries(side).map(([k,v])=>`<span class="pin ${v}">${E(k)}</span>`).join(' · ')||'—';
          const used=report.allModules.includes(t.key);
          entries.push(`<div class="libraryItem"><div><b>${E(t.name)}</b>${used?' <em>In rack</em>':''}
            <small><a class="nativeLink" href="${location.protocol==='file:'?'https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/':'native/'}?module=${encodeURIComponent(t.key)}">C++ · ${E(ArmStudy.engine(t)||'Open module')} ↗</a></small>
            <small>${E(t.inventory)} · ${info?info.bytes+' B':'Build required'}${t.frameBytes?' + '+t.frameBytes+' B display':''}</small>
            <div class="libraryPorts">${ports(t.inputs)} → ${ports(t.outputs)}</div></div>
            <button data-fw="module:${E(t.key)}" aria-label="Build ${E(t.name)}">Build</button><button data-rack="addType:${E(t.key)}" aria-label="Add ${E(t.name)}">+ Add</button></div>`);
        }
        total+=entries.length;
        return entries.length?`<details ${query||filter||!services&&['Surfaces','Displays & lights'].includes(name)?'open':''}>
          <summary>${E(name)} · ${entries.length}</summary>${entries.join('')}</details>`:'';
      }).join('');
      const note=services?settings.requests.length+' requested · Additional requirements travel with the plan. They have no execution or memory cost assigned yet.':
        settings.board.toUpperCase()+' reference images · Choose Add to wire a node in Design.';
      return `<p class="libraryNote" role="status">${total} matches · ${note}</p>`+(rows||'<p>Try a different name or group.</p>');
    }
    function search(input,report,settings){
      if(input.id==='librarySearch') query=input.value;
      else if(input.id==='libraryGroup') filter=input.value;
      else return;
      document.getElementById('libraryResults').innerHTML=results(report,settings);
    }
    return {catalogue,search,mode(next,text=''){mode=next;query=text;filter=''}};
  }
  return {roles,browser};
})();
