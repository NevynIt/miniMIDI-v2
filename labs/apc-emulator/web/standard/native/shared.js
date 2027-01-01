// ADR 0023 / 0029. One linked code package and two zero-initialized sections.
// Offsets in the ELF are virtual. The boot loader places them in the P0 plan.
export const sharedMagic = 0x53324d4d // MM2S
export const sharedHeader = 56
export function sramBytes(target) {
  if (target === 'rp2040') return 264 * 1024
  if (target === 'rp2350') return 520 * 1024
  throw Error('Unknown processor for shared SRAM.')
}
// Dual USB, queues, stacks, frames and SDK heap. PiZero also sends UAC2.
const runtimeBytes = target => (target === 'rp2040' ? 108 : 104) * 1024
export const origin = 0x20010000

export function validatePool(pool, destination, target) {
  const sram = sramBytes(target), system = runtimeBytes(target)
  const { modules, buffers, other, unit } = pool
  if (
    ![modules, buffers, other].every((n) => Number.isInteger(n) && n >= 0 && n % 1024 === 0) ||
    ![1024, 2048].includes(unit) ||
    !Number.isInteger(destination) ||
    destination < origin ||
    destination % unit ||
    destination - origin >= modules
  )
    throw Error('Choose a first slot in the module pool configured in Memory.')
  if (modules + buffers + other > sram - system)
    throw Error('The board needs ' + system / 1024 + ' KiB for USB and runtime services. Review reservations in Memory.')
}

export function placement(image, destination) {
  const { pool, split, fixups, entry, base } = image
  const sram = sramBytes(image.target), system = runtimeBytes(image.target)
  validatePool(pool, destination, image.target)
  if (
    image.format !== 'q15' ||
    base !== origin ||
    (pool.panel &&
      (!(image.symbols?.mm_panel & 1) ||
        image.symbols.mm_panel <= base ||
        image.symbols.mm_panel >= base + split.state))
  )
    throw Error('Invalid shared rack target or controller entry.')
  const { modules, buffers, other, unit } = pool
  const { state, rings, end } = split
  if (
    ![state, rings, end].every((n) => Number.isInteger(n) && n >= 0 && n <= sram && !(n % 8)) ||
    state > rings ||
    rings > end ||
    end !== image.bin.length ||
    entry - base >= state
  )
    throw Error('Invalid shared SRAM sections.')
  const length = state + fixups.length * 4 + sharedHeader
  const slots = Math.ceil(length / unit)
  const privateBytes = rings - state
  const ringBytes = end - rings
  const reserved = modules + buffers + other + privateBytes + system
  if (ringBytes > buffers) throw Error('Linked rings exceed the buffer budget.')
  if (reserved > sram) throw Error('P0 needs ' + (reserved - sram) + ' more bytes. Review Memory.')
  if (destination - origin + slots * unit > modules)
    throw Error(
      'Linked code and relocation records need ' +
        slots +
        ' consecutive slots. Review Modules KiB and the first slot.',
    )
  return { length, slots, privateBytes, ringBytes, reserved, system, sram }
}

export function relocate(image, destination, pointer) {
  const offset = pointer - image.base
  const { state } = image.split
  if (offset < state) return destination + offset
  return origin + image.pool.modules + offset - state
}

// Place mutable zero-fill at the end so no empty working memory travels in UF2.
export const script = `SECTIONS {
 . = 0x20010000;
 .text : { *(.text .text.*) }
 .rodata : { *(.rodata .rodata.*) }
 .ARM.exidx : { *(.ARM.exidx*) }
 .data : { *(.data .data.*) }
 .bss ALIGN(8) (NOLOAD) : { *(.bss .bss.* COMMON) }
 .mm_ring ALIGN(8) (NOLOAD) : { *(.mm_ring) . = ALIGN(8); }
}`
