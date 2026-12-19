"""Index private, bounded chunks received from A using the same browser code.
CRC for this transport was streamed on A. No library data leaves the workstation."""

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
    indexed = page.evaluate(
        """async data=>{
      const files=new Map();
      for(const [path,f] of Object.entries(data)){
        const ranges=f.pieces.map(([at,str])=>[at,Uint8Array.from(atob(str),c=>c.charCodeAt(0))]);
        files.set(path,{size:f.size,crc:f.crc,slice(pos,end){
          const a=ranges.find(([p,b])=>p<=pos&&end<=p+b.length);
          if(!a)throw Error('Request outside allowed metadata');
          return new Blob([a[1].slice(pos-a[0],end-a[0])])
        }});
      }
      const result=[], entries=[];
      for(const path of files.keys()){
        if(!/\\.(sf2|dspreset)$/i.test(path))continue;
        const pack=await prepare(files,path,undefined,file=>file.crc);
        entries.push(pack);
        result.push({bytes:Array.from(pack.bytes),sizes:pack.presets.map(p=>p.zones.length),warnings:pack.warnings.length,
          sources:pack.sources.length,total:pack.sources.reduce((a,f)=>a+f.file.size,0)})
      }
      result.push({bytes:Array.from(palette(entries).bytes)}); return result
    }""",
        json.loads((b / "meta.json").read_text()),
    )
    for i, rec in enumerate(indexed):
        packet = bytes(rec.pop("bytes"))
        file = b / f"bank{i}.mmi"
        file.write_bytes(packet)
        file.chmod(0o600)
        print(i, len(packet), rec)
    browser.close()
