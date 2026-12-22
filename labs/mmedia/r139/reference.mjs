import encoded from "./reference.js";
let vm;
export function render(patch, mode, n, expected) {
  if (!vm) {
    const code = Uint8Array.from(atob(encoded), (c) => c.charCodeAt(0));
    vm = new WebAssembly.Instance(new WebAssembly.Module(code), {}).exports;
    vm._initialize();
  }
  const pointer = vm.reference(patch, mode, n, parseInt(expected, 16));
  if (!pointer) throw Error("The generated notes did not match the reference.");
  const src = new Int16Array(vm.memory.buffer, pointer, 384000);
  const pcm = [new Int16Array(192000), new Int16Array(192000)];
  for (let i = 0; i < 192000; i++) {
    pcm[0][i] = src[2 * i];
    pcm[1][i] = src[2 * i + 1];
  }
  return { pcm, rate: 48000 };
}
