// One owner. Both commands and audio callbacks see the same C++ session.
class Train extends AudioWorkletProcessor {
  constructor({ processorOptions: { module } }) {
    super();
    this.core = new WebAssembly.Instance(module).exports;
    this.core._initialize();
    this.input = this.core.start_train();
    this.bytes = new Uint8Array(this.core.memory.buffer);
    this.pcm = new Int16Array(this.core.memory.buffer);
    this.left = 0;
    this.port.onmessage = ({ data: line }) => {
      if (!/^[ -~]{1,191}$/.test(line)) return this.port.postMessage('ERR');
      for (let i = 0; i < line.length; i++) this.bytes[this.input + i] = line.charCodeAt(i);
      this.bytes[this.input + line.length] = 0;
      let at = this.core.request_train(),
        result = '';
      while (this.bytes[at]) result += String.fromCharCode(this.bytes[at++]);
      this.port.postMessage(result);
    };
  }
  process(_, outputs) {
    const [left, right] = outputs[0];
    for (let i = 0; i < left.length; i++) {
      if (!this.left) {
        this.at = this.core.render_train() >> 1;
        this.left = 64;
      }
      left[i] = this.pcm[this.at++] / 32768;
      right[i] = this.pcm[this.at++] / 32768;
      this.left--;
    }
    return true;
  }
}
registerProcessor('train', Train);
