// Display the MM2 register state. All transitions go through the running C++ group.
export function mountRegisters(box, bank, controls, wake, kit) {
  box.replaceChildren()
  box.hidden = true
  if (!bank) return { paint: () => false }
  const { sounds, inserts, count } = bank.layout
  const label = (k) => RackModel.types[k].name
  const buttons = []
  const layerRows = []
  let last
  function group(title) {
    const row = document.createElement('div')
    row.setAttribute('role', 'group')
    row.setAttribute('aria-label', title)
    const name = document.createElement('b')
    name.textContent = title
    row.append(name)
    box.append(row)
    return row
  }
  function bind(row, name, action, value, lit) {
    const b = document.createElement('button')
    b.textContent = name
    b.dataset.action = action
    b.onclick = () => {
      wake()
      bank.change(action, value)
    }
    buttons.push([b, lit])
    row.append(b)
  }
  if (count) {
    const mode = group('Sounds')
    bind(mode, 'Solo', 'layer', 0, (s) => !s.layer)
    if (count > 1) bind(mode, 'Layer', 'layer', 1, (s) => s.layer)
    if (bank.layout.lists) {
      const layers = group('Edit layer')
      bank.layout.lists.forEach((list, i) => {
        bind(layers, 'Layer ' + (i + 1), 'focus', i, (s) => s.focus === i)
        const row = group('Layer ' + (i + 1))
        layerRows.push(row)
        for (const id of list)
          bind(row, label(sounds[id - 1]), 'sound', id - 1, (s) => s.active[i] === id)
      })
    } else {
      const row = group('Choose a sound')
      sounds.forEach((key, i) => bind(row, label(key), 'sound', i, (s) => s.active.includes(i + 1)))
    }
  }
  if (inserts.length) {
    const row = group('Inserts')
    if (inserts.length > 1) {
      bind(row, 'Single', 'chain', 0, (s) => !s.chain)
      bind(row, 'Chain', 'chain', 1, (s) => s.chain)
    }
    inserts.forEach((key, i) => bind(row, label(key), 'insert', i, (s) => s.fx & (1 << i)))
  }
  const status = document.createElement('output')
  status.setAttribute('aria-live', 'polite')
  box.append(status)
  function title() {
    const active = bank
      .state()
      .active.filter(Boolean)
      .map((id) => label(sounds[id - 1]))
    return (active.join(' + ') || 'Silent') + (kit ? ' · Kit on pads' : '')
  }
  function paint() {
    if (!controls.strict) {
      box.hidden = true
      return false
    }
    const s = bank.state()
    if (!box.hidden && last === s) return false
    box.hidden = false
    last = s
    layerRows.forEach((row, i) => (row.hidden = s.focus !== i))
    for (const [b, lit] of buttons) b.setAttribute('aria-pressed', String(!!lit(s)))
    const fx = inserts.filter((_, i) => s.fx & (1 << i)).map(label)
    status.textContent = [
      count ? s.active.filter(Boolean).length + ' / ' + count + ' registers' : '',
      s.full ? 'Full · tap a lit sound to release it' : '',
      inserts.length ? fx.join(' → ') || 'Dry' : '',
    ]
      .filter(Boolean)
      .join(' · ')
    return true
  }
  return { paint, title }
}
