// A named starting project and a literal performance with independent row IDs.
const Afterimage = (() => {
  const columns = ['id','frame','scoreTick','origin','kind','target','value','track','port','status','a','b','source'];
  const controls = ['milliBpm','instrument1','effect1','group1','pcA','pcB','cc74A','cc74B',
                    'pan','colour','feedback','cc1','cc64'];
  const keyFields = ['onFrame','status','key','velocity','source','track','port'];
  const kinds = ['tempo','instrument','effect','routes','parameter'];
  const sources = ['Glasshouse','P-85','APC','Web'];
  const named = (fields,values) => Object.fromEntries(fields.map((f,i)=>[f,values[i]]));
  const project = s => ({
    revision:'afterimage-1', hz:48000, ticksPerQuarter:2880000, quartersPerBar:4,
    startFrame:s.start, startTick:s.tick, lengthFrames:s.length, bars:8, barFrames:s.offsets,
    sources, bindings:['glasshouse-1','sweep-1'],
    installed:{instrument1:{10:'Felt',11:'Glass'},effect1:{20:'Room',21:'Echo'}},
    fixed:['track 0 → slot 1 → fx 1','track 2 → bass','track 5 → bell'],
    group1:{0:['track 0 → guest A','fx 1 → bus A'],1:['track 0 → guest B','fx 1 → bus B']},
    parameters:{1:'Sweep',2:'Colour'}, signedScale:10000,
    delivery:'Literal. The gate ends and echoes are already in the take.',
    controls:named(controls,s.project.controls),
    ...Object.fromEntries(['held','guestA','guestB'].map(k=>[k,s.project[k].map(a=>named(keyFields,a))]))
  });
  const csv = rows => [columns.join(','),...rows.map(r=>r.map((v,i)=>i===4?kinds[v]||'midi':v).join(','))].join('\n')+'\n';
  function restore(p, text) {
    const lines = text.trim().split(/\r?\n/);
    if (p.revision!=='afterimage-1' || p.hz!==48000 || p.bars!==8 ||
        p.ticksPerQuarter!==2880000 || lines.shift()!==columns.join(',') || lines.length>64)
      throw Error('Expected an Afterimage project and take.');
    const values = [p.startFrame,p.startTick,p.lengthFrames,...controls.map(k=>p.controls[k])];
    for (const k of ['held','guestA','guestB']) {
      if (!Array.isArray(p[k]) || p[k].length>16) throw Error('Invalid held keys.');
      values.push(p[k].length);
      for (const key of p[k]) values.push(...keyFields.map(f=>key[f]));
    }
    values.push(...p.barFrames,lines.length);
    for (const line of lines) {
      const row = line.split(',');
      if (row.length!==columns.length || (row[4]!=='midi' && !kinds.includes(row[4])) ||
          row.some((v,i)=>i!==4 && !/^-?\d+$/.test(v))) throw Error('Invalid take row.');
      row[4] = kinds.indexOf(row[4]);
      values.push(...row.map(Number));
    }
    if (!values.every(Number.isSafeInteger)) throw Error('Invalid number.');
    return 'restore '+values.join(' ');
  }
  function call(engine,command) {
    return JSON.parse(engine.ccall('run','string',['string'],[command]));
  }
  return {columns,controls,project,csv,restore,kinds,sources,call};
})();
if (typeof module!=='undefined') module.exports=Afterimage;
