"""Independent offline comparison. Only generated waveforms reach FluidSynth."""

from pathlib import Path
import math, os, statistics
from playwright.sync_api import sync_playwright

d = Path(__file__).resolve().parents[2]
b = d / "build-sampler"
media = Path(os.environ.get("MMEDIA", "/workspace/labs/mmedia/labs/mmedia"))
fluid = b / "fluid/package"
with sync_playwright() as pw:
    browser = pw.chromium.launch()
    page = browser.new_page()
    for path in [fluid / "externals/libfluidsynth-2.4.6.js", fluid / "dist/js-synthesizer.js"]:
        page.add_script_tag(path=str(path))
    for file in ["samples.js", "indexer.js"]:
        page.add_script_tag(
            content=(media / "src" / file)
            .read_text()
            .replace("export async", "async")
            .replace("export function", "function")
        )
    page.add_script_tag(
        content="var program=new Uint8Array(" + str(list((b / "player.wasm").read_bytes())) + ");"
    )
    result = page.evaluate("""async ()=>{
      await JSSynth.waitForReady();
      const p=new Int16Array(44100);
      for(let i=0;i<p.length;i++)p[i]=Math.round(14000*Math.sin(i*Math.PI*2/100));
      const bank=soundfont(new Uint8Array(p.buffer),"Sine"),name="tones.sf2",file=new File([bank],name);
      const idx=await prepare(new Map([[name,file]]),name);
      const vm=(await WebAssembly.instantiate(program)).instance.exports;
      vm._initialize();
      new Uint8Array(vm.memory.buffer,vm.image(),idx.bytes.length).set(idx.bytes);
      const reports=[];
      for(const key of [60,67,72]){
        const ref=new JSSynth.Synthesizer();
        ref.init(48000);
        ref.setReverbOn(false);ref.setChorusOn(false);
        const id=await ref.loadSFont(bank.buffer.slice(0));
        ref.midiProgramSelect(0,id,0,0);
        ref.midiNoteOn(0,key,110);
        let y=new Float32Array(24000);
        ref.render([y,new Float32Array(y.length)]);
        if(!vm.load(idx.bytes.length,0,8,1))throw Error("index");
        vm.send(144,key,110);
        const x=new Float32Array(y.length);
        for(let i=0;i<x.length;i+=64){
           while(vm.need()){
             const [f,pos,n]=new Uint32Array(vm.memory.buffer,vm.need(),3);
             new Uint8Array(vm.memory.buffer,vm.scratch(),n).set(bank.subarray(pos,pos+n));
             vm.supply(n);
           }
           x.set(new Int16Array(vm.memory.buffer,vm.render(0),64),i)
        }
        const frequency=a=>{
           let edges=[];
           for(let j=2400;j<a.length;++j)if(a[j-1]<=0&&a[j]>0)edges.push(j);
           return 48000*(edges.length-1)/(edges.at(-1)-edges[0])
        }
        // Ignore the attack. Compare shape after a small phase shift and gain normalization.
        let best=0;
        for(let shift=-128;shift<=128;shift++){
          let xx=0,yy=0,xy=0;
          for(let k=4800;k<20000;k++){
             let a=x[k],b=y[k+shift];xx+=a*a;yy+=b*b;xy+=a*b;
          }
          best=Math.max(best,xy/Math.sqrt(xx*yy));
        }
        reports.push([key,frequency(x),frequency(y),best]);
        ref.close();
      }
      return reports;
    }""")
    for key, actual, reference, corr in result:
        print(key, round(actual, 3), round(reference, 3), round(corr, 6))
        assert abs(1200 * math.log2(actual / reference)) < 1.5 and corr > 0.99
    browser.close()
