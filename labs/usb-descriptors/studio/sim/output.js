// Fixed16 packets travel directly between this sink and the WASM worker.
// No shared memory, timer or page repaint is required to sustain playback.
class StudioOutput extends AudioWorkletProcessor {
  constructor() {
    super();
    this.queue = [];
    this.pos = 0;
    this.gaps = 0;
    this.playing = false;
    this.port.onmessage = ({ data }) => {
      this.queue.push(data);
      if (this.queue.length >= 3) this.playing = true;
    };
  }
  process(_, [out]) {
    if (!this.playing) return true;
    for (let i = 0; i < out[0].length; i++) {
      const packet = this.queue[0];
      if (!packet) {
        this.gaps++;
        this.playing = false;
        break;
      }
      out[0][i] = packet.pcm[this.pos++] / 32768;
      out[1][i] = packet.pcm[this.pos++] / 32768;
      if (this.pos === packet.pcm.length) {
        this.pos = 0;
        this.queue.shift();
        packet.gaps = this.gaps;
        this.port.postMessage(packet, [packet.pcm.buffer]);
      }
    }
    return true;
  }
}
registerProcessor("studio-output", StudioOutput);
