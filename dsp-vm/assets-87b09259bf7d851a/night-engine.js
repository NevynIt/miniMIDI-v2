// The same standalone WASM module backs live keys and the offline score viewer.
export class Night {
  constructor(module) {
    this.w = new WebAssembly.Instance(module).exports
    this.w._initialize()
    this.memory = this.w.memory.buffer
    this.meter = new Uint32Array(this.memory,this.w.inspect(),20)
    this.right = new Int16Array(this.memory,this.w.right(),64)
  }
  state() {
    this.w.inspect()
    return this.meter
  }
  block() {
    const ptr = this.w.render()
    return this.left ??= new Int16Array(this.memory,ptr,64)
  }
}
