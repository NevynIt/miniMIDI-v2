// Named C++17 constants. All translation units in one link use the same definitions.
const array = (count, f) => Array.from({length:count}, (_,i) =>
  (i%12?'':'\n  ')+Math.round(f(i))).join(',');
const steps = array(128,i=>2**32*440*2**((i-69)/12)/48000);
const sine = array(256,i=>32767*Math.sin(i*Math.PI/128));
const tangent = array(127,i=>4096*Math.tan(Math.PI*i*128/48000));
export const header = `#pragma once
// Shared constants at 48 kHz. Change the generator and rebuild the entire group
// if its sample rate or numeric format changes.
namespace minimidi::tables {
// Q32 phase increment for MIDI keys 0 through 127. A4 is 440 Hz.
inline constexpr unsigned steps[128]={${steps}
};
// One periodic Q15 sine cycle, with no duplicated endpoint.
inline constexpr short wave[256]={${sine}
};
// tan(pi * f / 48000) in Q12 at 128 Hz intervals.
inline constexpr short tangent[127]={${tangent}
};
}
`;
export function share(src){
  let used=[];
  const body=src.replace(/static constexpr (unsigned|short) (steps|wave|tangent)\[\d*\]=\{([^}]*)\};\n\s*/g,(_,ty,name,raw)=>{
    if(raw.replace(/\s/g,'')!==({steps,wave:sine,tangent})[name].replace(/\s/g,''))throw Error('Table mismatch for '+name);
    used.push(name);
    return '';
  });
  const result=!used.length?body:body.replace('#include "minimidi.hpp"', '#include "minimidi.hpp"\n#include "tables.hpp"')
    .replace('void process(Block& c) noexcept {', 'void process(Block& c) noexcept {\n'+
      used.map(k=>'    using minimidi::tables::'+k+';').join('\n'));
  return {source:result,used};
}
