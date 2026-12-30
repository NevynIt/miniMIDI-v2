import {compileProject} from './compiler.js';

self.onmessage = async ({data}) => {
  try {
    const result = await compileProject(data.project, data.target);
    self.postMessage(result, [result.bin.buffer, result.elf.buffer]);
  } catch (error) {
    self.postMessage({ok: false, error: error.message || String(error)});
  }
};
