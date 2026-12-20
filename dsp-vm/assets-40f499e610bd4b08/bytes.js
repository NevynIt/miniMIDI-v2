// DVM1 and DVM2 end with the code, a 16-bit source line per PC and a 32-bit checksum.
// Work from the fixed-size tail, leaving the variable-length records to the VM.
export function codeOffset(image, count) {
  const offset = image.length - 4 - 6 * count
  const view = new DataView(image.buffer, image.byteOffset, image.byteLength)
  if (offset < 12 || view.getUint32(offset - 4, true) !== count)
    throw Error('Unexpected instruction layout')
  return offset
}
export const hex = (n, width = 2) => n.toString(16).toUpperCase().padStart(width, '0')

// Pair the original bytes with the VM's canonical disassembly, never the draft.
export function describeBytes(container, bytes, instruction, follow) {
  const [name, ...args] = instruction.split(/[, ]+/)
  const fields = [name.toUpperCase(), ...args.map((arg) => arg.toUpperCase())]
  if (name === 'read') fields[2] = 'IN' + args[1]
  if (name === 'write') fields[1] = 'OUT' + args[0]
  const branch = ['jmp', 'call', 'jz', 'jnz'].includes(name)
  const target = bytes[2] + bytes[3] * 256
  if (branch) {
    if (args.length === 1) fields[1] = ''
    fields[2] = 'PC ' + target
    fields[3] = 'high byte'
  } else {
    for (let i = 1; i < 4; i++) {
      if (bytes[i] >= 128 && name !== 'sel') fields[i] = 'Pool ' + (bytes[i] - 128)
    }
  }
  container.replaceChildren()
  bytes.forEach((value, i) => {
    const jump = branch && i === 2 && follow
    const cell = document.createElement(jump ? 'button' : 'span')
    if (jump) {
      cell.onclick = () => follow(target)
      cell.title = 'Follow branch to PC ' + target
      fields[i] += ' ↗'
    }
    if (branch && i === 3) cell.title = 'High byte of target PC ' + target
    if (fields[i]?.startsWith('Pool ')) cell.title = 'Literal ' + args[i - 1]
    const label = document.createElement('small')
    label.textContent = fields[i] || 'unused'
    cell.className = i === 0 ? 'opcode' : fields[i] ? 'operand' : ''
    cell.append(hex(value), label)
    container.append(cell)
  })
}
