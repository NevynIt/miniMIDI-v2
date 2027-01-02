import {script} from './shared.js';
// Adapted from rack-build.js. Each request gets a fresh virtual filesystem.
// The two LLVM backends cache their compiler modules independently.
import {validateProject, resolveImports, formats, cpu} from './link-project.js';
import {armImage, wasmImage} from './link-image.js';
import {memorySource} from './runtime-memory.js';

export {validateProject};

async function fetchAsset(url) {
  const response = await fetch(url);
  if (!response.ok) throw Error('Compiler asset unavailable ' + url.pathname);
  return new Uint8Array(await response.arrayBuffer());
}

export async function compileProject(project, target, readAsset = fetchAsset) {
  const {order, providers, base} = validateProject(project, target);
  const wasm = target === 'wasm32';
  const asset = name => readAsset(new URL(name, import.meta.url));
  async function unpack(name) {
    const bytes = await asset(name);
    if (bytes[0] !== 31) return bytes; // Some hosts already decoded gzip.
    const decoded = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'));
    const response = new Response(decoded, {headers: {'content-type': 'application/wasm'}});
    return name.endsWith('.wasm.gz') ? response : new Uint8Array(await response.arrayBuffer());
  }
  const {createSession, setAssetLoader} = wasm ?
    await import('../toolchain/bundle.js?native-wasm') : await import('../toolchain/bundle.js?native-arm');
  setAssetLoader(name => {
    if (name.endsWith('.tar')) return new Uint8Array(1024);
    const prefix = wasm && name === 'llvm.core.wasm' ? 'wasm32-' : '';
    return unpack('../toolchain/' + prefix + name + '.gz');
  });
  const session = createSession();
  const decoder = new TextDecoder();
  let log = '';
  const stderr = chunk => {
    if (chunk && log.length < 16384) log += decoder.decode(chunk, {stream: true});
  };
  const failed = message => Error(message + '\n' + log.trim());
  await Promise.all(['abi.hpp', 'module.hpp'].map(async name => session.writeFile(name, await asset(name))));
  if (!wasm) await session.writeFile('runtime.a', await unpack('runtime-armv6m.a.gz'));
  await session.writeFile('entry.hpp', '#include "abi.hpp"\nextern "C" int mm_run(mm::Frame*);\n');
  for (const [file, text] of Object.entries(project.files)) await session.writeFile('project/' + file, text);
  const arch = wasm ? ['--target=wasm32-unknown-unknown'] :
    ['--target=arm-none-eabi', '-mcpu=' + cpu[target], '-mthumb', '-mfloat-abi=soft', '-mno-movt'];
  async function compile(file, output, options) {
    const args = ['clang++', ...arch, '-std=c++17', '-Os', '-ffreestanding', '-fno-exceptions',
      '-fno-rtti', '-nostdinc', '-ffunction-sections', '-fdata-sections', '-ffp-contract=off',
      '-Werror=global-constructors', '-Werror=exit-time-destructors', '-Werror=return-type',
      ...options, '-c', file, '-o', output];
    if (await session.clang(args, {stderr})) throw failed('Compile failed for ' + file);
  }
  const objects = new Map(), sources = [];
  for (const id of order) {
    for (const file of providers.get(id).sources) {
      const object = 'unit' + objects.size + '.o';
      await compile('project/' + file, object, ['-I.', '-Iproject', '-include', 'entry.hpp',
        ...(project.pool&&!wasm?['-DMM_SHARED']:[]), '-DMM_FORMAT=' + formats[project.format]]);
      objects.set(object, {id, file});
      sources.push({id, file, bytes: (await session.readFile(object)).length});
    }
  }
  await session.writeFile('memory.cpp', memorySource);
  await compile('memory.cpp', 'memory.o', ['-fno-builtin']);
  const inputs = [...objects.keys(), 'memory.o'];
  if (!wasm) inputs.push('runtime.a');
  let table = '';
  const stdout = chunk => { if (chunk) table += decoder.decode(chunk); };
  if (await session.exec(['llvm-nm', '-P', '-A', '--extern-only', '--no-demangle', ...inputs], {stdout, stderr}))
    throw failed('Could not inspect object symbols.');
  const dependencies = resolveImports(table, objects, providers, project.root, wasm);
  if(project.pool&&!wasm)await session.writeFile('shared.ld',script);
  const panel=project.pool?.panel;
  const link = wasm ?
    ['wasm-ld', '--no-entry', '--export=mm_run', ...(panel?['--export=mm_panel']:[]), '--export-memory', '--export=__heap_base',
      '--stack-first', '-z', 'stack-size=65536', '--initial-heap=65536', project.layout?.samples?.length?'--max-memory=34603008':project.circuit?'--max-memory=8650752':project.pool?'--max-memory=720896':'--max-memory=196608', '--Map=module.map'] :
    ['ld.lld', '--emit-relocs', '--nmagic', ...(project.pool?['-Tshared.ld']:['-Ttext=0x' + base.toString(16)]), ...(panel?['--undefined=mm_panel']:[]), '--entry=mm_run'];
  if (await session.exec([...link, '--gc-sections', '--fatal-warnings', '--no-demangle', '-o', 'module', ...inputs], {stderr}))
    throw failed('Link failed.');
  const linked = await session.readFile('module');
  const image = wasm ? await wasmImage(linked, decoder.decode(await session.readFile('module.map'))) :
    armImage(linked, base, project.pool, target);
  return {ok: true, target, format: project.format, order, sources, dependencies, log, ...image};
}
