const fs=require("node:fs");
const m=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync("build/map.wasm"))).exports;
for(const line of fs.readFileSync("inputs","utf8").trim().split("\n")){
 const [op,x]=line.split(" ").map(Number);
 console.log([op,x,op===8?m.reset():m.run(op,x),...Array.from({length:11},(_,i)=>m.field(i))].join(","));
}
