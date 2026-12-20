import { codeOffset, describeBytes, hex } from './bytes.js'

const $ = (id) => document.getElementById(id)
const pageSize = 128

export function inspectImage({ image, code, listing, binaryLines, source, profile }, select) {
  const start = codeOffset(image, code.length)
  const lines = start + code.length * 4
  const offset = (pc) => start + pc * 4
  const sections = [
    [0, 'Header'],
    [8, 'Definitions & literals'],
    [start - 4, 'Instruction count'],
    [start, 'Instructions'],
    [lines, 'Source lines'],
    [image.length - 4, 'Checksum'],
  ]
  const rows = $('hexRows')
  const buttons = code.map(({ op, line }, pc) => {
    const row = document.createElement('button')
    row.className = 'hexRow'
    row.dataset.pc = pc
    row.title = 'Line ' + line + ' · ' + op
    row.onclick = () => select(pc)
    const at = offset(pc)
    const values = [
      hex(at, 6),
      pc,
      hex(image[at]),
      Array.from(image.subarray(at + 1, at + 4), (x) => hex(x)).join(' '),
      op,
    ]
    for (const text of values) {
      const field = document.createElement('span')
      field.textContent = text
      row.append(field)
    }
    return row
  })
  const disassembly = listing.split('\n')
  const assembly = source.split('\n')
  const guide = profile === 'FLOAT32' ? 'guide.html' : 'guide.html?profile=' + profile
  rows.replaceChildren()
  buttons.forEach((row, pc) => {
    const labels = disassembly
      .slice(pc ? binaryLines[pc - 1] : 0, binaryLines[pc] - 1)
      .filter((s) => s.endsWith(':'))
    if (labels.length) {
      const label = document.createElement('div')
      label.className = 'hexLabel'
      label.textContent = labels.join(' ')
      rows.append(label)
    }
    rows.append(row)
  })
  $('hexRange').textContent = '0x' + hex(start, 6) + ' – 0x' + hex(lines - 1, 6)
  $('fileSection').replaceChildren(...sections.map(([at, name]) => new Option(name, at)))
  const pages = Math.ceil(image.length / pageSize)
  $('filePages').textContent = '/ ' + pages
  $('filePage').max = pages
  let chosen = -1,
    marked = -1,
    page = 0

  const sectionAt = (index) => sections.findLast(([start]) => start <= index)
  function showFile(n, jump) {
    page = Math.max(0, Math.min(Math.floor(n), pages - 1))
    $('filePage').value = page + 1
    $('filePrev').disabled = page === 0
    $('fileNext').disabled = page === pages - 1
    const base = page * pageSize,
      end = Math.min(image.length, base + pageSize)
    const dump = $('fileRows')
    dump.replaceChildren()
    const section = sectionAt(jump ?? base)[0]
    $('fileSection').value = section
    const next = sections.find(([at]) => at > section)?.[0] ?? image.length
    $('fileRange').textContent = '0x' + hex(section, 6) + ' · ' + (next - section) + ' B'
    for (let at = base; at < end; at += 8) {
      const row = document.createElement('div')
      row.append(hex(at, 6))
      let ascii = ''
      for (let i = at; i < Math.min(at + 8, end); i++) {
        const inCode = i >= start && i < lines
        const pc = Math.floor((i - start) / 4)
        const byte = document.createElement(inCode ? 'button' : 'span')
        byte.title = '0x' + hex(i, 6) + ' · ' + sectionAt(i)[1]
        if (inCode) {
          byte.className = (i - start) % 4 ? 'operand' : 'opcode'
          byte.title += ' · PC ' + pc + ' · ' + code[pc].op
          byte.onclick = () => {
            toggleFile(false)
            select(pc)
          }
          if (pc === chosen) byte.classList.add('currentByte')
        }
        if (i === section) byte.classList.add('sectionStart')
        if (i === jump) byte.classList.add('jump')
        byte.textContent = hex(image[i])
        row.append(byte)
        ascii += image[i] >= 32 && image[i] < 127 ? String.fromCharCode(image[i]) : '·'
      }
      const text = document.createElement('samp')
      text.textContent = ascii
      row.append(text)
      dump.append(row)
    }
    dump.scrollTop = Math.max(0, (dump.querySelector('.jump')?.offsetTop || 0) - 35)
  }
  function toggleFile(open) {
    $('fileView').hidden = !open
    $('instructionView').hidden = open
    $('fileToggle').textContent = open ? 'Instructions' : 'Full file'
    if (open) showFile(offset(chosen) / pageSize, offset(chosen))
    else if (chosen >= 0) reveal(buttons[chosen])
  }
  $('fileToggle').onclick = () => toggleFile($('fileView').hidden)
  $('fileSection').onchange = (e) => showFile(+e.target.value / pageSize, +e.target.value)
  $('filePage').onchange = (e) => showFile(+e.target.value - 1)
  $('filePrev').onclick = () => showFile(page - 1)
  $('fileNext').onclick = () => showFile(page + 1)
  function reveal(row) {
    if (
      row.offsetTop < rows.scrollTop ||
      row.offsetTop + row.offsetHeight > rows.scrollTop + rows.clientHeight
    )
      rows.scrollTop = row.offsetTop - rows.clientHeight * 0.38
  }
  toggleFile(false)
  return (pc, bp) => {
    buttons[marked]?.classList.remove('hasBreak')
    marked = bp
    buttons[bp]?.classList.add('hasBreak')
    buttons[chosen]?.removeAttribute('aria-current')
    chosen = pc
    const row = buttons[pc]
    row.setAttribute('aria-current', 'true')
    if (!$('fileView').hidden) showFile(offset(pc) / pageSize, offset(pc))
    else reveal(row)
    const { op, line } = code[pc]
    const name = op.split(' ')[0]
    const original = assembly[line - 1].split(/[;#]/, 1)[0].trim()
    $('hexSelection').textContent = 'PC ' + pc + ' · Line ' + line + ' · ' + original
    $('opGuide').href = guide + '#op-' + name
    $('opGuide').textContent = name.toUpperCase() + ' ↗'
    describeBytes($('hexFields'), image.subarray(offset(pc), offset(pc) + 4), op, select)
  }
}
