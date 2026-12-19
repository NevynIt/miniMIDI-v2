"""Choose a real sample spanning each fragmented-file boundary.
Make bounded playback windows for the timing fixture. Never copy sample bytes."""

import json, os
from pathlib import Path
from playwright.sync_api import sync_playwright

d = Path(__file__).resolve().parents[2]
b = d / "build-sampler"
media = Path(os.environ.get("MMEDIA", "/workspace/labs/mmedia/labs/mmedia"))
with sync_playwright() as pw:
    browser = pw.chromium.launch()
    page = browser.new_page()
    page.add_script_tag(
        content=(media / "src/indexer.js")
        .read_text()
        .replace("export async", "async")
        .replace("export function", "function")
    )
    out = page.evaluate(
        """async ([data,edges])=>{
      const [path,f]=Object.entries(data)[0];
      const ranges=f.pieces.map(([at,str])=>[at,Uint8Array.from(atob(str),c=>c.charCodeAt(0))]);
      f.slice=(pos,end)=>{
        const a=ranges.find(([p,b])=>p<=pos&&end<=p+b.length);
        if(!a)throw Error('Request outside allowed metadata');
        return new Blob([a[1].slice(pos-a[0],end-a[0])])
      };
      const bank=await prepare(new Map([[path,f]]),path,undefined,file=>file.crc);
      const zones=bank.presets.flatMap(p=>p.zones);
      let programs=[],matches=[];
      for(const split of edges){
        if(split>=f.size)continue;
        const eligible=zones.filter(z=>z.offset<split&&z.offset+z.frames*2>split);
        const z=eligible.find(z=>z.rate<=48000&&z.gain>.01)??eligible[0];
        if(!z)continue;
        const frame=(split-z.offset)/2;
        const shift=Math.max(0,frame-Math.round(z.rate*.24));
        // Play a short dry, unity-gain solo excerpt around the edge. Keeping
        // controls constant isolates storage from preset-specific modulation.
        const voice={...z,offset:z.offset+2*shift,frames:z.frames-shift,begin:0,end:0,loop:0,
          attack:0,decay:0,sustain:1,release:1,gain:1,pan:0,cents:0,root:60,low:1,high:127,lo:0,hi:127};
        matches.push({before:frame-shift,after:z.frames-frame,rate:z.rate});
        programs.push({bank:0,program:programs.length,title:'crossing',zones:[voice]})
      }
      const count=programs.length;
      const gm=(b,p)=>bank.presets.find(x=>x.bank===b&&x.program===p);
      const pieces=[
        [gm(128,0),[36,38,42,46]],
        [gm(0,16),[60]],
        [gm(0,0),[60,64,67,72]]
      ];
      if(pieces.every(([p])=>p)){
        for(const [p,keys] of pieces)
          programs.push({...p,bank:0,program:programs.length,zones:p.zones.filter(z=>keys.some(k=>k>=z.lo&&k<=z.hi))});
      }
      return {programs:bank.presets.length,regions:zones.length,matches,
       bytes:[...pack(bank.sources,programs.slice(0,count))],suite:[...pack(bank.sources,programs)]};
    }""",
        [json.loads((b / "fragment.json").read_text()), json.loads((b / "edges.json").read_text())],
    )
    path = b / "cross.mmi"
    path.write_bytes(bytes(out.pop("bytes")))
    path.chmod(0o600)
    suite = b / "suite.mmi"
    suite.write_bytes(bytes(out.pop("suite")))
    suite.chmod(0o600)
    print(out)
    browser.close()
