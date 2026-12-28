import { buildStack, expansionNames } from './stack.mjs'
import { inspect } from './model/index.mjs'

const $ = id => document.getElementById(id)
const bases = {
  base: ['Bay 1', 'Bay 2', 'Bay 3', 'Bay 4'],
  baseTwo: ['Top 1', 'Top 2', 'Underside 3', 'Underside 4'],
  compact: ['Top', 'Bottom']
}
const make = (name, text) => {
  const el = document.createElement(name)
  el.textContent = text
  return el
}

export function mountStack(library, apply, inspectBoard) {
  const base = $('stack-base'), sd = $('stack-sd'), preview = $('stack-preview')
  const rows = $('stack-bays'), use = $('stack-build')
  const drafts = new Map()
  let bays, source

  function load(stack) {
    base.value = stack.base
    sd.checked = stack.sd
    bays = structuredClone(stack.bays)
    drafts.set(base.value, bays)
    draw()
  }

  function build() {
    return buildStack({ base: base.value, sd: sd.checked, bays: structuredClone(bays) }, library())
  }

  function review() {
    preview.replaceChildren()
    use.disabled = true
    try {
      const {design, notes} = build()
      const report = inspect(design, library())
      preview.append(make('strong', design.buses.length + ' buses · ' + design.connections.length + ' connections'))
      const info = make('details', '')
      info.append(make('summary', 'Review connections and limits'))
      for (const c of design.connections) {
        const pins = Object.entries(c.pins).map(([k,v]) => k.toUpperCase() + ' ' + v).join(', ')
        info.append(make('p', c.component + ' · ' + c.bus + ' · ' + pins))
      }
      for (const note of notes) info.append(make('p', note))
      preview.append(info)
      if (report.issues.length) {
        preview.append(make('p', report.issues[0].message))
        return
      }
      use.disabled = false
    } catch (error) {
      preview.append(make('p', error.message))
    }
  }

  function draw(focus) {
    rows.replaceChildren()
    bays.forEach((bay, i) => {
      const label = bases[base.value][i]
      const box = make('fieldset', '')
      box.append(make('legend', label))
      const terminal = ['ui','led'].includes(bay.at(-1))
      const count = Math.min(4, bay.length + Number(!terminal))
      for (let j = 0; j < count; j++) {
        const row = make('div', '')
        const select = make('select', '')
        select.id = 'bay-' + i + '-' + j
        select.setAttribute('aria-label', label + ' layer ' + (j + 1))
        select.add(new Option(bay[j] ? 'Remove layer' : 'Add expansion…', ''))
        for (const [id, name] of Object.entries(expansionNames)) {
          const option = new Option(name, id)
          option.disabled = j < bay.length - 1 && ['ui','led'].includes(id)
          select.add(option)
        }
        select.value = bay[j] || ''
        select.onchange = () => {
          if (select.value) bay[j] = select.value
          else bay.splice(j, 1)
          draw(select.id)
        }
        row.append(make('span', String(j+1)), select)
        if (bay[j]) {
          const parts = make('button', 'Parts')
          parts.setAttribute('aria-label', label + ' layer ' + (j+1) + ' parts')
          parts.onclick = () => inspectBoard(bay[j] === 'audio' ? 'codec' : bay[j])
          row.append(parts)
        }
        box.append(row)
      }
      if (terminal) box.append(make('small', 'This board ends the stack.'))
      rows.append(box)
    })
    review()
    if (focus) $(focus)?.focus({preventScroll:true})
  }

  base.onchange = () => {
    bays = drafts.get(base.value) ?? bases[base.value].map(() => [])
    drafts.set(base.value, bays)
    draw()
  }
  sd.onchange = review
  $('stack-parts').onclick = () => inspectBoard(base.value)
  $('stack-example').onclick = () => load({base:'baseTwo', sd:true, bays:[['processing','ui'],['audio','led'],[],[]]})
  use.onclick = () => {
    try {
      const {design} = build()
      if (inspect(design,library()).issues.length) return review()
      apply(design)
    } catch (error) {
      preview.textContent = error.message
    }
  }
  $('builder').addEventListener('toggle', () => {
    if ($('builder').open) review()
  })
  base.onchange()
  return design => {
    if (design.stack && source !== design.stack) {
      source = design.stack
      $('stack-restore').disabled = false
      $('stack-restore').onclick = () => load(source)
    } else if (!design.stack) {
      source = null
      $('stack-restore').disabled = true
    }
  }
}
