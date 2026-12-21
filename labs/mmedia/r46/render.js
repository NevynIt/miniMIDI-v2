// Feed the R04 replay to R12, using the same actual reader, VM and 64-frame
// buffers as the existing sample browser. Never start a hardware audio device.
import { engine, fill } from "../src/sampler.js";

export async function sampler(pack) {
  const vm = await engine();
  new Uint8Array(vm.memory.buffer, vm.image(), pack.bytes.length).set(
    pack.bytes,
  );
  if (!vm.load(pack.bytes.length, 0, 6, 1))
    throw Error("The sampler rejected set.mmi");
  vm.budget(800);
  return vm;
}

export async function render({ project, pack, events }) {
  const vm = await sampler(pack);
  const frames = project.song.endFrameExclusive;
  const pcm = [new Int16Array(frames), new Int16Array(frames)];
  let row = 0;
  for (let frame = 0; frame < frames; frame += 64) {
    while (row < events.length && events[row][0] === frame) {
      const [, , status, key, value] = events[row++];
      vm.send(status, key, value);
    }
    await fill(vm, pack);
    const left = vm.render(project.mix.insert === "Ember");
    pcm[0].set(new Int16Array(vm.memory.buffer, left, 64), frame);
    pcm[1].set(new Int16Array(vm.memory.buffer, vm.right(), 64), frame);
  }
  const [
    blocks,
    attacks,
    releases,
    steals,
    starved,
    missing,
    clipped,
    peakVoices,
    dropped,
  ] = new Uint32Array(vm.memory.buffer, vm.counts(), 9);
  if (
    row !== events.length ||
    starved ||
    missing ||
    dropped ||
    clipped ||
    steals ||
    vm.active()
  )
    throw Error(
      "Incomplete sampler replay · " +
        [row, starved, missing, dropped, clipped, steals, vm.active()].join(
          "/",
        ),
    );
  return { pcm, blocks, attacks, releases, peakVoices };
}
