import createLabModule from './lab.mjs';

// Owns temporary WASM buffers for each call; returned samples are copied to JS.
export async function createClient(options = {}) {
  let module = await createLabModule(options);
  if (module._lab_abi_version() !== 1) throw new Error('Unsupported lab ABI');
  const capacity = module._lab_max_samples();
  return {
    version: 1, capacity,
    run(samples, gain) {
      if (!module) throw new Error('Client disposed');
      if ((!Array.isArray(samples) && !(samples instanceof Int16Array)) || samples.length > capacity)
        throw new RangeError(`Provide an array of at most ${capacity} samples`);
      if (!Array.from(samples).every(x => Number.isInteger(x) && x >= -32768 && x <= 32767))
        throw new RangeError('Samples must be signed 16-bit integers');
      if (!Number.isInteger(gain) || gain < -2147483648 || gain > 2147483647)
        throw new RangeError('Gain must be a signed 32-bit integer');
      let input = 0, output = 0;
      try {
        if (samples.length) {
          input = module._malloc(samples.length * 2);
          output = module._malloc(samples.length * 2);
          if (!input || !output) throw new Error('WASM allocation failed');
          // Both allocations may grow memory: acquire the current view afterwards.
          module.HEAP16.set(samples, input / 2);
        }
        const status = module._lab_apply_gain(input, output, samples.length, gain);
        const result = status === 0
          ? Array.from(module.HEAP16.subarray(output / 2, output / 2 + samples.length)) : [];
        return { status, output: result };
      } finally {
        if (input) module._free(input);
        if (output) module._free(output);
      }
    },
    dispose() { module = null; } // Releases this wrapper's reference; VM memory is GC-managed.
  };
}
