import {sramBytes} from './shared.js';
import {slotEnd} from './link-project.js';

const decoder = new TextDecoder();

// Keep p_memsz, not just p_filesz. A replacement must reset .bss and alignment
// gaps even if the previous image left nonzero bytes in the same slot.
export function armImage(elf, base, pool, target) {
  const limit=pool?base+sramBytes(target):slotEnd;
  const view = new DataView(elf.buffer, elf.byteOffset, elf.byteLength);
  const u32 = at => view.getUint32(at, true), u16 = at => view.getUint16(at, true);
  if (u32(0) !== 0x464c457f || elf[4] !== 1 || elf[5] !== 1 || u16(16) !== 2 || u16(18) !== 40)
    throw Error('Expected an Arm ELF32 executable.');
  const entry = u32(24), segments = [];
  let bytes = 0, code = 0, data = 0, zero = 0, rodata = 0;
  let executable = false;
  for (let i = 0; i < u16(44); i++) {
    const p = u32(28) + i * u16(42);
    if (u32(p) === 7) throw Error('Thread-local storage is unavailable.');
    if (u32(p) !== 1) continue;
    const start = u32(p + 4), address = u32(p + 8), offset = address - base;
    const size = u32(p + 16), space = u32(p + 20), flags = u32(p + 24);
    if (address !== u32(p + 12) || space < size || start + size > elf.length)
      throw Error('Invalid ELF load segment.');
    if (offset < 0 || address + space > limit)
      throw Error('Image exceeds the receiver SRAM budget. Available at this base ' + (limit - base) + ' bytes.');
    if (segments.some(s => s.offset < offset + space && offset < s.offset + s.space))
      throw Error('Overlapping ELF load segments.');
    if (flags & 1) {
      code += size;
      if (entry - 1 >= address && entry - 1 + 2 <= address + size) executable = true;
    } else if (flags & 2) data += size;
    else rodata += size;
    zero += space - size;
    bytes = Math.max(bytes, offset + space);
    segments.push({offset, start, size, space});
  }
  // llvm-nm clears Thumb bits. Read st_value directly for callable addresses.
  const split = {end:bytes};
  const names=u32(u32(32)+u16(50)*u16(46)+16);
  const symbols = Object.create(null);
  for (let i = 0; i < u16(48); i++) {
    const h = u32(32) + i * u16(46), kind = u32(h + 4);
    if(pool && kind===8 && (u32(h+8)&2)){
      const at=names+u32(h);
      const name=decoder.decode(elf.subarray(at,elf.indexOf(0,at)));
      if(name==='.bss')split.state=u32(h+12)-base;
      else if(name==='.mm_ring')split.rings=u32(h+12)-base;
      else throw Error('Unexpected zero-fill section '+name);
    }
    if((u32(h+8)&2)&&u32(h+32)>(pool?.unit??2048))
      throw Error('A section exceeds the selected slot alignment.');
    if ([14, 15, 16].includes(kind) && u32(h + 20))
      throw Error('Static constructors and destructors are unavailable. Use init() and stop().');
    if (kind !== 2) continue;
    const strings = u32(u32(32) + u32(h + 24) * u16(46) + 16);
    const start = u32(h + 16), end = start + u32(h + 20);
    for (let at = start; at < end; at += 16) {
      const type = elf[at + 12] & 15, value = u32(at + 4);
      if ((type !== 1 && type !== 2) || !u16(at + 14) || value < base || value >= base + bytes) continue;
      const pos = strings + u32(at);
      const name = decoder.decode(elf.subarray(pos, elf.indexOf(0, pos)));
      // Preserve hidden runtime helpers, omit ordinary file-local symbols.
      if ((elf[at + 12] >> 4) || name.startsWith('__')) symbols[name] = value;
    }
  }
  if (!(entry & 1) || !executable || symbols.mm_run !== entry)
    throw Error('Missing executable Thumb mm_run entry.');
  if(pool && (!Number.isInteger(split.state)||!Number.isInteger(split.rings)||segments.some(s=>s.size && s.offset+s.size>split.state) ||
      (pool.panel && (!(symbols.mm_panel&1)||symbols.mm_panel-base>=split.state))))
    throw Error('Unexpected shared rack layout or missing panel entry.');
  const bin = new Uint8Array(bytes);
  for (const {offset, start, size} of segments) bin.set(elf.subarray(start, start + size), offset);
  // LLD already resolved the symbols. Keep only absolute in-image pointers.
  // Never infer that a word is an address from its bit pattern.
  const fixups=[];
  const section=i=>u32(32)+i*u16(46);
  const relative=new Set([3,10,30,42,51,102,103]); // REL32, Thumb calls/branches, PREL31
  for(let i=0;i<u16(48);i++){
    const h=section(i),kind=u32(h+4);
    if(kind!==9&&kind!==4)continue; // SHT_REL / SHT_RELA
    const target=section(u32(h+28));
    if(!(u32(target+8)&2))continue; // No debug sections are installed.
    const sym=section(u32(h+24));
    if(kind!==9||u32(h+36)!==8||u32(sym+4)!==2||u32(sym+36)!==16)
      throw Error('Unsupported Arm relocation section.');
    const data=new DataView(bin.buffer,bin.byteOffset,bin.byteLength);
    for(let p=u32(h+16),end=p+u32(h+20);p<end;p+=8){
      const offset=u32(p)-base,info=u32(p+4),type=info&255;
      if(type===0)continue;
      const symbol=u32(sym+16)+(info>>>8)*16;
      const ndx=u16(symbol+14),value=u32(symbol+4);
      if(!ndx||ndx>=u16(48)||!(u32(section(ndx)+8)&2)||value<base||value>base+bytes)
        throw Error('Address reference escapes this replaceable group.');
      if(relative.has(type)){
        if(pool && (offset<split.state)!==(value-base<split.state))
          throw Error('Relative reference crosses the module and working state boundary.');
        continue;
      }
      if(type!==2||offset%4||offset<0||offset+4>bytes)
        throw Error('Unsupported Arm relocation '+type+' at offset '+offset);
      const pointer=data.getUint32(offset,true);
      if(pointer<base||pointer>base+bytes)throw Error('Pointer outside the linked group.');
      fixups.push(offset);
    }
  }
  fixups.sort((a,b)=>a-b);
  if(new Set(fixups).size!==fixups.length)throw Error('Repeated relocation site.');
  return {...(pool?{pool,split}:{}),bin, elf, entry, base, symbols, fixups, footprint: {bytes, code, rodata, data, zero}};
}

// LLD's WebAssembly name subsection gives real function indices. They are
// independent of file offsets and of the addresses of objects in linear memory.
function wasmFunctions(module) {
  const [section] = WebAssembly.Module.customSections(module, 'name');
  const bytes = new Uint8Array(section), symbols = Object.create(null);
  let pos = 0;
  function readULEB() {
    let n = 0, shift = 0;
    for (; pos < bytes.length && shift < 35; shift += 7) {
      const b = bytes[pos++];
      n |= (b & 127) << shift;
      if (!(b & 128)) return n >>> 0;
    }
    throw Error('Malformed WebAssembly name section.');
  }
  while (pos < bytes.length) {
    const id = bytes[pos++], length = readULEB(), end = pos + length;
    if (id === 1) {
      for (let n = readULEB(); n > 0; n--) {
        const index = readULEB(), size = readULEB();
        symbols[decoder.decode(bytes.subarray(pos, pos + size))] = index;
        pos += size;
      }
    }
    pos = end;
  }
  return symbols;
}

export async function wasmImage(bin, map) {
  const module = await WebAssembly.compile(bin);
  const exports = WebAssembly.Module.exports(module);
  const has = (name, kind) => exports.some(e => e.name === name && e.kind === kind);
  if (WebAssembly.Module.imports(module).length || !has('mm_run', 'function') ||
      !has('memory', 'memory') || !has('__heap_base', 'global'))
    throw Error('Expected standalone WebAssembly with mm_run, memory and __heap_base.');
  const symbols = wasmFunctions(module);
  if (symbols.mm_run === undefined || symbols.__wasm_call_ctors !== undefined)
    throw Error('Expected direct mm_run entry without static constructors.');
  for (const [, address, name] of map.matchAll(/^ *([a-f\d]+) +[a-f\d]+ +[a-f\d]+ {12,}(\S+)$/gmi))
    symbols[name] = parseInt(address, 16);
  return {bin, elf: new Uint8Array(), entry: symbols.mm_run, base: 0, symbols, footprint: {bytes: bin.length}};
}
