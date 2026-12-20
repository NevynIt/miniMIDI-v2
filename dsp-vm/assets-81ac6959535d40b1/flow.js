// Follow the actual first frame through calls, branches and selected buffers.
// Track signal producers separately for each channel. Ignore phase bookkeeping.
export function paths(engine, code) {
  const f = engine.f,
    signals = new Map(),
    selections = new Map(),
    destinations = new Map(),
    calls = []
  const get = (r) => signals.get(r) || []
  const unique = (nodes) => Array.from(new Map(nodes.map((n) => [n.name, n])).values()).slice(-10)
  const set = (r, nodes) => signals.set(r, unique(nodes))
  const put = (r, nodes) => {
    set(r, nodes)
    if (/^out\d+$/.test(r)) destinations.set(r.slice(3), get(r))
  }
  const owner = (name, pc) => ({ name, pc })
  for (let n = 0; n < 2048 && f.pc() >= 0 && f.frame() === 0; n++) {
    const pc = f.pc()
    if (!code[pc]) break
    const [op, a, b, c] = code[pc].op.split(/[, ]+/)
    const tag = (name) => owner(name, pc)
    const src = (r) => (/^in\d+$/.test(r) ? [tag('In ' + r.slice(2))] : get(r))
    const context = calls.at(-1)
    switch (op) {
      case 'call':
        calls.push(tag(a))
        break
      case 'ret':
        calls.pop()
        break
      case 'sel':
        selections.set(a, b)
        break
      case 'mov':
      case 'lit':
        set(a, get(b))
        break
      case 'read':
        set(a, [tag('In ' + b)])
        break
      case 'sample':
      case 'next':
        set(a, [tag('Sine ' + (selections.get('i0') && context ? selections.get('i0') : b))])
        break
      case 'noise':
        set(a, [tag('Noise')])
        break
      case 'lookup':
      case 'interp':
      case 'lkp_arr': {
        const base = selections.get(a) || a
        set('out', [tag(op + ' ' + base)])
        break
      }
      case 'write':
        put('out' + a, [...get(b), tag('Out ' + a)])
        break
      case 'native':
        set(b, [...get(b), ...get(c), tag(a)])
        break
      case 'filter':
        set(a, [...get(a), tag('Filter')])
        break
      case 'add':
      case 'sub':
      case 'mul': {
        const nodes = [...get(a), ...get(b)]
        if (context) nodes.push(context)
        else if (get(b).length) nodes.push(tag(op))
        set(a, nodes)
        break
      }
      case 'clear':
        put(a, [tag('Clear')])
        break
      case 'copy':
        put(a, src(b))
        break
      case 'mix':
        put(a, [...get(a), ...src(b), tag('Mix')])
        break
      case 'gain':
      case 'biquad':
        put(a, [...get(a), tag(op)])
        break
    }
    if (!f.step()) break
  }
  const groups = new Map()
  for (const [ch, nodes] of destinations) {
    const chain = nodes.filter((n) => !n.name.startsWith('Out '))
    const key = chain.map((n) => n.name).join('|')
    if (!groups.has(key)) groups.set(key, { sources: [], ops: [], outputs: [] })
    const group = groups.get(key)
    if (!group.outputs.length) {
      for (const node of chain) {
        if (/^(In |Noise|Sine |interp |lookup |lkp_arr )/.test(node.name)) group.sources.push(node)
        else group.ops.push(node)
      }
    }
    group.outputs.push(owner('Out ' + ch, nodes.at(-1)?.pc ?? 0))
  }
  return [...groups.values()]
}
