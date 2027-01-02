import {validatePool} from './shared.js';
// Validation happens before fetching the toolchain or writing its virtual files.
export const slotStart = 0x20010000, slotEnd = 0x20020000;
export const formats = {q15: 1, f32: 2, f16: 3};
export const cpu = {rp2040: 'cortex-m0plus', rp2350: 'cortex-m33', wasm32: null};
const identifier = /^[a-zA-Z0-9_][a-zA-Z0-9_.-]*$/;
const headers = new Set(['abi.hpp', 'module.hpp']);

export function validateProject(project, target) {
  if (typeof target !== 'string' || !Object.hasOwn(cpu, target)) throw Error('Unknown target.');
  if (!project || typeof project !== 'object') throw Error('Expected a project.');
  const {format, files, units, root, base = slotStart} = project;
  if (typeof format !== 'string' || !Object.hasOwn(formats, format))
    throw Error('Choose an audio format of q15, f32 or f16.');
  if (project.pool) {
    if (!['rp2040','rp2350','wasm32'].includes(target) || root !== 'rack' || base !== slotStart)
      throw Error('Expected a local RP rack.');
    validatePool(project.pool, project.destination ?? base, target==='wasm32'?project.pool.target||'rp2350':target);
  } else if (!Number.isInteger(base) || base < slotStart || base >= slotEnd || base % 2048)
    throw Error('Use a 2 KiB aligned base in [0x20010000, 0x20020000).');
  if (!files || typeof files !== 'object' || Array.isArray(files)) throw Error('Missing project files.');
  for (const [file, text] of Object.entries(files)) {
    const parts = file.split('/');
    if (!/\.(cpp|hpp|h)$/.test(file) || !parts.every(part => identifier.test(part) &&
        !Object.hasOwn(Object.prototype, part)) || typeof text !== 'string')
      throw Error('Expected a relative C++ source or header path and text for ' + file);
    if (headers.has(parts.at(-1))) throw Error('Reserved system header ' + file);
    for (let i = 1; i < parts.length; i++) {
      const parent = parts.slice(0, i).join('/');
      if (Object.hasOwn(files, parent)) throw Error('File used as a directory ' + parent);
    }
  }
  if (!Array.isArray(units) || !units.length) throw Error('Missing project units.');
  const providers = new Map(), owners = new Map();
  for (const unit of units) {
    if (!unit || typeof unit !== 'object') throw Error('Invalid project unit.');
    const {id, sources, requires = []} = unit;
    if (typeof id !== 'string' || !identifier.test(id)) throw Error('Invalid unit ID.');
    if (providers.has(id)) throw Error('Duplicate unit ' + id);
    if (!Array.isArray(requires) || requires.some(x => typeof x !== 'string') ||
        new Set(requires).size !== requires.length) throw Error('Invalid or duplicate requires in ' + id);
    if (!Array.isArray(sources) || !sources.length) throw Error('Missing sources in ' + id);
    for (const file of sources) {
      if (typeof file !== 'string' || !file.endsWith('.cpp') || !Object.hasOwn(files, file))
        throw Error('Missing .cpp source ' + file + ' in ' + id);
      if (owners.has(file)) throw Error('Duplicate source ' + file + ' in ' + owners.get(file) + ' and ' + id);
      owners.set(file, id);
    }
    providers.set(id, {id, sources, requires});
  }
  for (const file of Object.keys(files))
    if (file.endsWith('.cpp') && !owners.has(file)) throw Error('Unassigned source ' + file);
  if (!providers.has(root)) throw Error('Missing root provider ' + root);
  const stack = [], ordered = new Set();
  function visit(id) {
    if (ordered.has(id)) return;
    if (stack.includes(id)) throw Error('Dependency cycle ' + [...stack, id].join(' → '));
    if (!providers.has(id)) throw Error('Missing provider ' + id + ' required by ' + stack.at(-1));
    stack.push(id);
    for (const dependency of providers.get(id).requires) visit(dependency);
    stack.pop();
    ordered.add(id);
  }
  visit(root);
  for (const id of providers.keys())
    if (!ordered.has(id)) throw Error('Unreachable provider ' + id + '. Add the missing requires edge from a consumer.');
  return {order: [...ordered], providers, base};
}

// Resolve real references from relocatable objects. Declarations alone do not
// cause an import. Check before dead-code removal so even stale calls are visible.
export function resolveImports(table, objects, providers, root, wasm) {
  const definitions = new Map(), imports = [], dependencies = [];
  const runtime = new Set(wasm ? ['__stack_pointer', '__indirect_function_table'] : []);
  for (const row of table.trim().split('\n')) {
    if (!row) continue;
    const columns = row.match(/^(\S+): (.+) (\S) [\da-f]+ [\da-f]+$/i);
    if (!columns) throw Error('Unexpected llvm-nm output ' + row);
    const [, name, symbol, kind] = columns;
    const object = objects.get(name);
    if (!object) {
      if (name !== 'memory.o' && !name.startsWith('runtime.a[')) throw Error('Unknown object ' + name);
      if (kind !== 'U') runtime.add(symbol);
      continue;
    }
    if (kind === 'U' || kind === 'w' || kind === 'v') {
      imports.push({...object, symbol});
      continue;
    }
    const previous = definitions.get(symbol);
    // Inline C++ definitions can legitimately occur in more than one object.
    if (previous && (kind === 'W' || kind === 'V')) continue;
    if (previous && previous.kind !== 'W' && previous.kind !== 'V')
      throw Error('Duplicate symbol ' + symbol + ' in ' + previous.file + ' and ' + object.file);
    definitions.set(symbol, {...object, kind});
  }
  const entry = definitions.get('mm_run');
  if (entry?.id !== root || entry.kind !== 'T')
    throw Error('Root ' + root + ' must define extern "C" int mm_run(mm::Frame*).');
  for (const {id, file, symbol} of imports) {
    const provider = definitions.get(symbol);
    if (!provider) {
      if (runtime.has(symbol)) continue;
      throw Error('Unresolved symbol ' + symbol + ' imported by ' + id + ' in ' + file);
    }
    if (provider.id === id) continue;
    if (!providers.get(id).requires.includes(provider.id))
      throw Error('Undeclared dependency in ' + file + '. ' + id + ' requires ' + provider.id + ' for ' + symbol);
    dependencies.push({from: id, to: provider.id, symbol});
  }
  return dependencies;
}
