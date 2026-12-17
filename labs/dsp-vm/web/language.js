import { instructions } from './opcodes.js'
import { declarations, declarationGroups, declarationLine } from './declarations.js'
import { operands, operandGroups } from './operands.js'

const $ = (id) => document.getElementById(id)
const node = (tag, cls, ...children) => {
  const el = document.createElement(tag)
  el.className = cls
  el.append(...children)
  return el
}
const link = (id, text) => {
  const a = node('a', '', text)
  a.href = '#' + id
  return a
}
export const declarationId = (key) => 'decl-' + key.slice(1)
const operandId = (key) => 'arg-' + key
const roles = (entry) => (entry.args ? entry.args.split(', ') : [])

// The opcode atlas and worked operand examples share the same click targets.
export function operandLinks(entry, focus = '') {
  return roles(entry).flatMap((key, i) => {
    const a = link(operandId(key), key)
    a.title = operands[key].title
    if (key === focus) a.setAttribute('aria-current', 'true')
    return i ? [', ', a] : [a]
  })
}

function declarationBody(key, entry) {
  const form = node('code', 'form', [key, ...entry.fields.map(([name]) => name)].join(' '))
  const list = node('dl', 'fieldList')
  for (const [field, value, description] of entry.fields) {
    const label = node('dt', '', node('small', '', field), node('code', '', value))
    list.append(node('div', '', label, node('dd', '', description)))
  }
  const example = node('pre', 'refExample', declarationLine(key))
  const related = entry.links.map((id) => {
    const [type, term] = id.split('-')
    if (type === 'decl')
      return link(
        id,
        Object.keys(declarations).find((name) => declarationId(name) === id),
      )
    return link(id, type === 'op' ? term.toUpperCase() : term)
  })
  return [
    node('p', '', entry.purpose),
    form,
    example,
    list,
    node('h5', '', 'In use'),
    node('pre', 'refExample', entry.use),
    node('p', '', entry.result),
    mistake(entry),
    node('div', 'seeAlso', 'Related', ...related),
  ]
}
function mistake(entry) {
  return node(
    'div',
    'incorrect',
    node('h5', '', 'Rejected by the assembler'),
    node('code', '', entry.bad),
    node('p', '', entry.fix),
  )
}
function operandBody(key, entry) {
  const [opcode, ...args] = entry.good.split(/[, ]+/)
  const op = instructions.find((o) => o.name === opcode)
  const focusIndex = roles(op).indexOf(key)
  const signature = node('div', 'signature', link('op-' + opcode, opcode), ' ', ...operandLinks(op, key))
  const line = node('pre', 'refExample', opcode, ' ')
  args.forEach((value, i) => {
    if (i) line.append(', ')
    line.append(i === focusIndex ? node('mark', '', value) : value)
  })
  const examples = node('div', 'binding', signature, line)
  const related = instructions
    .filter((o) => roles(o).includes(key))
    .map((o) => link('op-' + o.name, o.name.toUpperCase()))
  const setupDeclarations = new Set(entry.setup?.match(/^\.\w+/gm))
  const setupLinks = [...setupDeclarations].map((name) => link(declarationId(name), name))
  return [
    node('h5', '', 'Accepts'),
    node('p', '', entry.accepts),
    examples,
    node('p', '', entry.result),
    node('p', '', entry.rule),
    ...(entry.setup
      ? [
          node(
            'details',
            '',
            node('summary', '', 'Example setup'),
            node('pre', 'refExample', entry.setup),
            ...(setupLinks.length ? [node('div', 'seeAlso', 'Declarations', ...setupLinks)] : []),
          ),
        ]
      : []),
    mistake(entry),
    node('div', 'seeAlso', 'Used by', ...related),
  ]
}

function buildIndex(prefix, section, groups, definitions, idFor, body, initial) {
  const index = $(prefix + 'Index'),
    cards = $(prefix + 'Cards')
  for (const [group, keys] of Object.entries(groups)) {
    const row = node('div', 'termGroup', node('h4', '', group))
    for (const key of keys) {
      const entry = definitions[key],
        id = idFor(key)
      const a = link(id, key)
      a.title = entry.title
      if (key === initial) a.setAttribute('aria-current', 'true')
      row.append(a)
      const up = link(section, '↑ Index')
      const title = node('h4', '', node('code', '', key), entry.title, up)
      const card = node('article', 'termCard', title, ...body(key, entry))
      card.id = id
      card.hidden = key !== initial
      cards.append(card)
    }
    index.append(row)
  }
}
export function initReference() {
  buildIndex(
    'decl',
    'declarations',
    declarationGroups,
    declarations,
    declarationId,
    declarationBody,
    '.param',
  )
  buildIndex('arg', 'operands', operandGroups, operands, operandId, operandBody, 'signal')
}

export function showReference(id) {
  const card = $(id)
  if (!card?.classList.contains('termCard')) return
  const section = card.closest('.reference')
  for (const panel of card.parentElement.children) panel.hidden = panel !== card
  for (const a of section.querySelectorAll('.termIndex a')) {
    if (a.hash === '#' + id) a.setAttribute('aria-current', 'true')
    else a.removeAttribute('aria-current')
  }
  return matchMedia('(max-width: 800px)').matches ? card : section
}
