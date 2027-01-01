import { mountVerification } from './verification/panel.mjs'
import { reconcileChecks } from './verification/model.mjs'
import { portExplorer } from './ports/panel.mjs'
import {
  hardware,
  packedBoard,
  portableDesign,
  unpackDesign,
} from './model/hardware.mjs'
import { boards } from './inventory/boards.mjs'
import { loadBoard } from './inventory/index.mjs'
import {
  assembly,
  assemblyView,
  groupBlocks,
  resetAssembly,
} from './assembly.mjs'
import { mountStack } from './stack-view.mjs'
import { mountInventory } from './inventory/index.mjs'
import * as model from './model/index.mjs'
import { wiring, detach } from './wiring.mjs'
const { read, write, inspect } = model

const $ = (id) => document.getElementById(id)
const node = (tag, text, cls = '') => {
  const item = document.createElement(tag)
  item.textContent = text
  item.className = cls
  return item
}
function button(text, action, cls) {
  const item = node('button', text, cls)
  item.onclick = action
  return item
}
const verification = mountVerification($('verify'))
let design = {
  kind: 'hardware-design',
  version: 1,
  name: $('name').value,
  primary: null,
  components: [],
  buses: [],
  connections: [],
  groups: [],
  assembly: [],
  locks: [],
}
let profiles = [],
  selected,
  files
// Profile slots remain stable through edits to revision, name and ID.
const PROJECT = -1
let active = PROJECT
const drafts = new Map()
const current = (key) => (key === PROJECT ? design : profiles[key])
const latest = (id) =>
  profiles.reduce(
    (best, p) =>
      p.id === id && (!best || p.revision > best.revision) ? p : best,
    null,
  )
const component = () => design.components.find((c) => c.id === selected)
const selectedProfile = () => latest(component()?.profile)
const broken = (key) => drafts.get(key)?.error
const notice = (message) => ($('notice').textContent = message)
const count = (items, one, many = one + 's') =>
  items.length + ' ' + (items.length === 1 ? one : many)
const hex = (n) => '0x' + n.toString(16).padStart(2, '0')

function portView(port) {
  const row = node('span', '', 'port ' + port.role)
  const bus =
    { i2c: 'I²C', spi: 'SPI', i2s: 'I²S', tdm: 'TDM', sdio: 'SDIO' }[
      port.bus
    ] || port.bus
  row.append(node('b', bus + ' · ' + port.role), node('small', port.id))
  if (port.native)
    for (const [signal, pins] of Object.entries(port.native))
      row.append(node('small', signal.toUpperCase() + ' · ' + pins.join(', ')))
  if (Array.isArray(port.signals))
    row.append(node('small', port.signals.join(' · ')))
  if (port.channels)
    row.append(node('small', port.channels + ' switch channels'))
  const a = port.address
  if (a)
    row.append(
      node(
        'span',
        a.fixed
          ? 'Fixed address ' + hex(a.fixed) + ' (' + a.fixed + ')'
          : a.choices.map(hex).join(' or ') + ' · ' + a.method,
      ),
    )
  return row
}

function changeDesign(next, selection, replacing = false) {
  if (broken(PROJECT))
    return notice('Repair or revert Design YAML before changing blocks.')
  if (!replacing && model.reconcile) next = model.reconcile(design, next)
  inspect(next, profiles)
  design = next
  selected = selection
  drafts.delete(PROJECT)
  notice('')
  render()
}

function add(p, target) {
  let id = p.id,
    n = 2
  while ([...design.components, ...design.groups].some((c) => c.id === id))
    id = p.id + '-' + n++
  const part = { id, profile: p.id, revision: p.revision }
  if (p.usb?.selector) part.usbMode = 'detect'
  changeDesign(
    {
      ...design,
      primary: target ? id : design.primary,
      components: [...design.components, part],
    },
    id,
  )
  if (component()?.id === id) {
    if (p.usbPort) {
      active = PROJECT
      render()
      explorer.usb()
      $('usb-route-' + id)?.focus()
      return
    }
    show(profiles.indexOf(p), 'blocks')
    $('blocks').querySelector('[aria-pressed=true]')?.focus()
  }
}

function show(key, destination = 'caption') {
  active = key
  render()
  if (destination === 'caption') return jumpEditor()
  openPanel($(destination))
  $(destination).scrollIntoView({ block: 'nearest' })
}

function selectedProfileMissing() {
  const primary = design.components.find((c) => c.id === design.primary)
  return primary && !latest(primary.profile)
}

const explorer = portExplorer()
const pcbs = {}
let savedBoards = {}
let syncStack
function render(editing = false) {
  const check = inspect(design, profiles)
  design = reconcileChecks(design, check)
  syncStack?.(design)
  const view = assemblyView(design, () => render())
  const target =
    selectedProfileMissing() ||
    check.issues.some((i) =>
      ['missing-primary', 'invalid-primary'].includes(i.code),
    )
  $('name').value = design.name
  $('current-design').textContent =
    design.name === 'Untitled design' ? '' : design.name
  $('name').disabled = !!broken(PROJECT)
  $('step').textContent = target
    ? 'Choose your primary board or platform.'
    : 'Add a component to your design.'
  $('parts').replaceChildren()
  for (const [i, p] of profiles.entries()) {
    if (p !== latest(p.id) || (target && p.type === 'peripheral')) continue
    const item = button('', () => add(p, target))
    const label = node(
      'span',
      p.ports.some((port) => port.bus === 'sdio')
        ? 'SDIO · ' + p.name.replace(/microSD/i, 'card')
        : p.name,
    )
    item.title = p.name
    if (p.ports.some((port) => port.bus === 'sdio'))
      item.setAttribute('aria-label', 'Add SDIO · ' + p.name)
    label.append(node('small', p.type + ' · r' + p.revision))
    item.append(label)
    item.disabled = !!broken(PROJECT)
    $('parts').append(item)
  }
  $('status').textContent = check.incomplete
    ? 'Incomplete design'
    : 'Wiring checks clear'
  $('blocks').replaceChildren()
  if (!design.components.length) {
    const empty = node('div', '', 'empty')
    empty.append(
      node('h2', 'Choose a target to start'),
      node('p', 'Pick a board from the library or open a saved design.'),
    )
    $('blocks').append(empty)
  }
  const h = hardware(design, check, { ...pcbs, ...savedBoards })
  groupBlocks(view, check, design, h)
  if (!component() || view.hidden.has(selected))
    selected = design.components.find((c) => !view.hidden.has(c.id))?.id
  for (const c of design.components) {
    if (view.hidden.has(c.id)) continue
    const p = check.resolved.get(c.id)
    const block = button(
      '',
      () => {
        selected = c.id
        show(p ? profiles.indexOf(p) : PROJECT, 'selection')
        $('blocks')
          .querySelector('[aria-pressed=true]')
          ?.focus({ preventScroll: true })
      },
      'block',
    )
    block.dataset.instance = c.id
    block.setAttribute('aria-pressed', String(selected === c.id))
    const head = node('strong', p?.name ?? c.profile)
    head.append(
      node(
        'small',
        (design.primary === c.id ? 'Primary' : (p?.type ?? 'Missing')) +
          ' · ' +
          c.id,
      ),
    )
    block.append(head)
    for (const cpu of h.processors.filter(
      (cpu) => cpu.host === c.id && cpu.host !== cpu.id,
    ))
      head.append(node('small', cpu.ref + ' · ' + cpu.platform))
    if (p?.usbPort)
      block.append(
        node(
          'span',
          c.usb
            ? c.usb.processor + ' · ' + c.usb.controller + ' USB'
            : 'Choose a controller in USB ports',
          'port',
        ),
      )
    else if (p?.ports.length) block.append(...p.ports.map(portView))
    else
      block.append(
        node('span', p ? 'No ports declared' : 'Profile unavailable', 'port'),
      )
    for (const port of p?.usb?.ports ?? [])
      block.append(
        node(
          'span',
          port.id + ' · USB ' + port.role + ' · ' + port.connector,
          'port',
        ),
      )
    $('blocks').append(block)
  }
  $('checks').replaceChildren()
  for (const w of check.warnings)
    $('checks').append(
      node(
        'div',
        w.component +
          ' · ' +
          w.profile +
          ' saved at revision ' +
          w.saved +
          ', local revision ' +
          w.current +
          '. Review before saving with the local revision.',
        'warn',
      ),
    )
  for (const i of check.issues) {
    if (!design.components.length || check.wiringIssues?.includes(i)) continue
    const message = {
      'missing-primary': 'Choose a primary board.',
      'invalid-primary': 'A peripheral cannot be the primary board.',
      'missing-profile':
        i.component +
        ' needs profile “' +
        i.profile +
        '”. Import it to see its ports.',
      unconnected: i.component + ' · ' + i.port + ' is unconnected.',
      'choose-address': i.component + ' needs an address choice.',
    }[i.code]
    if (message) $('checks').append(node('div', message))
  }
  const c = component(),
    p = selectedProfile()
  $('selection').replaceChildren()
  if (c) {
    const details = $('selection')
    details.append(
      node('strong', 'Selected · ' + c.id + ' · ' + (p?.name || c.profile)),
    )
    if (p) {
      details.append(
        node(
          'small',
          'Local revision ' + p.revision + ' · Source: ' + p.source,
        ),
      )
      if (p.usb || p.usbPort)
        details.append(
          button('USB ports', () => explorer.usb(c.usb?.processor ?? c.id)),
        )
      details.append(
        button('Edit profile YAML', () => show(profiles.indexOf(p))),
      )
    }
    const remove = button('Remove component', () => {
      if (view.members.has(c.id))
        return notice('Ungroup this component before removing it.')
      const next = detach(design, c.id, notice)
      if (!next) return
      changeDesign(
        {
          ...next,
          primary: design.primary === c.id ? null : design.primary,
          components: design.components
            .filter((x) => x !== c)
            .map((x) =>
              x.usb?.processor === c.id ? { ...x, usb: undefined } : x,
            ),
        },
        null,
      )
      show(PROJECT, 'blocks')
    })
    remove.id = 'remove'
    remove.disabled = !!broken(PROJECT)
    details.append(
      remove,
      node('small', 'Ports describe capabilities. Plan connections below.'),
    )
  }
  wiring(
    $('wiring'),
    design,
    profiles,
    check,
    !!broken(PROJECT),
    (next) => changeDesign(next, selected),
    notice,
    view,
    (id) => explorer.bus(id),
  )
  assembly({
    d: design,
    check,
    view,
    files,
    pick,
    download,
    notice,
    disabled: !!broken(PROJECT),
    commit: (next) => changeDesign(next, selected),
  })
  verification.render({
    d: design,
    check,
    disabled: [...drafts.values()].some(draft => !!draft.error),
    commit: (next) => changeDesign(next, selected),
  })
  if (h.review.length && !check.incomplete) {
    $('status').textContent = 'Review board differences'
    for (const s of h.review) $('checks').append(node('div', s, 'warn'))
  }
  explorer.update({
    d: design,
    check,
    view,
    h,
    disabled: !!broken(PROJECT),
    commit: (next) => changeDesign(next, selected),
    select(id) {
      if (view.hidden.has(id)) view.expand(true, view.hidden.get(id).id)
      const block = [...$('blocks').querySelectorAll('[data-instance]')].find(
        (item) => item.dataset.instance === id,
      )
      if (block) {
        openPanel(block)
        block.click()
      }
    },
    layout(key, positions) {
      if (broken(PROJECT)) return
      const maps = { ...design.extensions?.portLayout?.maps }
      if (Object.keys(positions).length) maps[key] = positions
      else delete maps[key]
      const extensions = { ...design.extensions }
      if (Object.keys(maps).length) extensions.portLayout = { version: 1, maps }
      else delete extensions.portLayout
      if (Object.keys(extensions).length) design.extensions = extensions
      else delete design.extensions
      drafts.delete(PROJECT)
      if (active === PROJECT) $('source').value = write(design)
    },
  })
  const project = active === PROJECT
  $('project').setAttribute('aria-pressed', String(project))
  $('profile').disabled = !p
  $('profile').setAttribute('aria-pressed', String(!project))
  const shared = project ? p : current(active)
  const matches = project || p === shared
  const context = shared
    ? shared.name + ' · ' + shared.id + ' r' + shared.revision
    : c
      ? 'Missing profile · ' + c.profile
      : design.name
  $('instance').replaceChildren()
  for (const part of design.components) {
    if (view.hidden.has(part.id)) continue
    $('instance').add(
      new Option(
        part.id + ' · ' + (check.resolved.get(part.id)?.name || part.profile),
        part.id,
      ),
    )
  }
  $('instance').disabled = !c
  $('instance').value = selected || ''
  $('caption').textContent = project
    ? 'Design YAML · ' + design.name
    : 'Shared profile YAML · ' + context
  $('instance').onchange = (e) => {
    selected = e.target.value
    const profile = selectedProfile()
    active = profile ? profiles.indexOf(profile) : PROJECT
    render()
    $('instance').focus()
  }
  $('help').textContent = project
    ? 'Edit the design here. Save design adds the resolved profiles, GPIOs and board netlists. Save raw YAML exports only this draft.'
    : (matches ? '' : 'The selected block does not use this revision. ') +
      'Changes affect all matching instances (' +
      design.components.filter((x) => check.resolved.get(x.id) === shared)
        .length +
      '). Keep the profile ID to update them together.'
  if (!editing)
    $('source').value = drafts.get(active)?.text ?? write(current(active))
  const profile = current(active)
  const preview = project
    ? [
        count(design.components, 'component'),
        count(design.buses, 'bus', 'buses'),
        count(design.connections, 'connection'),
      ].join(' · ')
    : [
        profile.name,
        ...profile.ports.map((port) =>
          port.address?.fixed ? hex(port.address.fixed) : port.id,
        ),
      ].join(' · ')
  $('preview').textContent = preview
  $('error').textContent = broken(active)
    ? 'Showing the last valid diagram. Fix the text or revert.\n' +
      broken(active)
    : ''
  $('source').setAttribute('aria-invalid', String(!!broken(active)))
  $('reset').hidden = !broken(active)
  $('pending').replaceChildren()
  if ([...drafts.values()].some((d) => d.error)) {
    $('pending').append(
      node(
        'p',
        'Invalid drafts stay in this tab. Save each as raw YAML before leaving.',
      ),
    )
  }
  for (const [key, d] of drafts)
    if (d.error)
      $('pending').append(
        button(
          'Repair ' + (key === PROJECT ? 'design' : current(key).id) + ' draft',
          () => show(key),
        ),
      )
}

function edit(text) {
  const draft = { text }
  try {
    const project = active === PROJECT
    const value = read(text, project ? 'hardware-design' : 'hardware-profile')
    const next = profiles.slice()
    if (!project) next[active] = value
    inspect(project ? value : design, next)
    if (project)
      design = model.reconcile ? model.reconcile(design, value) : value
    else profiles = next
    notice('')
  } catch (e) {
    draft.error = e.message
  }
  drafts.set(active, draft)
  render(true)
}
$('source').oninput = (e) => edit(e.target.value)
$('project').onclick = () => show(PROJECT)
$('profile').onclick = () => show(profiles.indexOf(selectedProfile()))
$('reset').onclick = () => {
  if (confirm('Discard this invalid text and restore the last valid YAML?')) {
    drafts.delete(active)
    render()
  }
}
$('name').onchange = (e) => {
  const name = e.target.value.trim()
  if (name) changeDesign({ ...design, name }, selected)
  else e.target.value = design.name
}

function download(blob, name) {
  const a = node('a', '')
  a.href = URL.createObjectURL(blob)
  a.download = name
  a.click()
  setTimeout(() => URL.revokeObjectURL(a.href), 30000)
}
async function attempt(action) {
  notice('')
  try {
    await action()
  } catch (e) {
    notice(
      e.message +
        ' Check the file and try again. For damaged YAML, use Open raw YAML.',
    )
  }
}
function pick(action) {
  const input = document.createElement('input')
  input.type = 'file'
  input.onchange = () => attempt(() => action(input.files[0]))
  input.click()
}
$('raw').onclick = () =>
  download(
    new Blob([$('source').value]),
    (active === PROJECT ? 'design' : current(active).id) + '.draft.yaml',
  )
$('restore').onclick = () => {
  const key = active
  pick(async (file) => {
    const text = await file.text()
    if (
      !confirm(
        'Replace the current ' +
          (key === PROJECT ? 'design' : current(key).id) +
          ' text with this draft?',
      )
    )
      return
    active = key
    $('source').value = text
    edit(text)
  })
}
function jumpEditor() {
  openPanel($('source'))
  $('source').focus({ preventScroll: true })
  document
    .querySelector('label[for=instance]')
    .scrollIntoView({ block: 'start' })
}
function replaceDesign(input) {
  const snapshot = unpackDesign(input)
  const next = snapshot.design
  const merged = profiles.slice(),
    conflicts = [],
    restored = []
  for (const p of snapshot.profiles) {
    const i = merged.findIndex(
      (q) => q.id === p.id && q.revision === p.revision,
    )
    if (i < 0) {
      const local = latest(p.id)
      if (!local || p.revision > local.revision)
        restored.push(p.id + ' saved at revision ' + p.revision)
      merged.push(p)
    } else if (write(merged[i]) !== write(p)) {
      conflicts.push(i)
      merged[i] = p
    }
  }
  inspect(next, merged)
  const inUse =
    drafts.has(PROJECT) ||
    design.name !== 'Untitled design' ||
    ['components', 'buses', 'connections', 'groups', 'assembly', 'locks'].some(
      (key) => design[key].length,
    ) ||
    design.primary !== null
  if (
    inUse &&
    !confirm(
      'Replace this design and its YAML draft with “' +
        next.name +
        '”? Download any edits you want to keep first. Your profile library stays open.',
    )
  )
    return false
  if (
    conflicts.length &&
    !confirm(
      'Use the embedded profiles for ' +
        conflicts.map((i) => profiles[i].id).join(', ') +
        '? This replaces different local copies and their drafts at the same revision. Cancel to keep this workspace.',
    )
  )
    return false
  for (const i of conflicts) drafts.delete(i)
  profiles = merged
  savedBoards = snapshot.boards
  drafts.delete(PROJECT)
  active = PROJECT
  verification.reset()
  resetAssembly()
  explorer.reset()
  for (const section of document.querySelectorAll('details[open]'))
    section.open = false
  changeDesign(next, next.primary, true)
  window.scrollTo(0, 0)
  if (restored.length)
    notice('Restored embedded profiles · ' + restored.join(', '))
  return true
}
$('open').onclick = () =>
  pick(async (file) => {
    replaceDesign(await files.readDesign(file))
  })

async function referenceAsset(file) {
  const res = await fetch(new URL('./designs/' + file, import.meta.url))
  if (!res.ok) throw Error('Could not open ' + file + '.')
  return res
}
async function openReference(file) {
  const response = await referenceAsset(file)
  return replaceDesign(await files.readDesign(await response.blob()))
}
$('references').ontoggle = async () => {
  const list = $('design-list')
  if (!$('references').open || list.children.length) return
  list.textContent = 'Loading designs…'
  try {
    const items = await (await referenceAsset('index.json')).json()
    const sections = new Map()
    for (const { file, family, name, description } of items) {
      if (
        !name ||
        !family ||
        !description ||
        !/^[-a-zA-Z0-9_]+[.]ya?ml$/.test(file)
      )
        throw Error('Invalid reference design.')
      if (!sections.has(family)) {
        const group = node('details', '', 'design-family')
        group.append(node('summary', family))
        sections.set(family, group)
      }
      const entry = button('', () => attempt(() => openReference(file)))
      entry.dataset.design = file
      entry.append(node('strong', name), node('small', description))
      sections.get(family).append(entry)
    }
    if (!sections.size) throw Error('No reference designs found.')
    for (const group of sections.values())
      group.firstChild.append(node('span', String(group.childElementCount - 1)))
    list.replaceChildren(...sections.values())
  } catch (e) {
    list.textContent = e.message + ' Close and reopen to retry.'
  }
}
$('save').onclick = () =>
  attempt(async () => {
    if (
      broken(PROJECT) &&
      !confirm(
        'Save the last valid design? Use Save raw YAML to keep your invalid text.',
      )
    )
      return
    const copy = portableDesign(design, profiles, { ...pcbs, ...savedBoards })
    download(await files.writeDesign(copy), 'design.yaml')
  })
$('export').onclick = () =>
  attempt(async () => {
    if (
      [...drafts].some(([key, d]) => key !== PROJECT && d.error) &&
      !confirm(
        'Save the last valid profiles? Use Save raw YAML for each invalid draft.',
      )
    )
      return
    download(await files.writeLibrary(profiles), 'library.zip')
  })
$('load').onclick = () =>
  pick(async (file) => {
    const incoming = await files.readLibrary(file)
    inspect(design, incoming)
    const next = profiles.slice(),
      replaced = []
    for (const p of incoming) {
      const index = profiles.findIndex(
        (q) => q.id === p.id && q.revision === p.revision,
      )
      if (index < 0) next.push(p)
      else if (write(p) !== write(profiles[index])) {
        replaced.push(index)
        next[index] = p
      }
    }
    inspect(design, next)
    if (
      replaced.length &&
      !confirm(
        'Replace these local profiles and their drafts? ' +
          replaced
            .map((i) => profiles[i].id + ' r' + profiles[i].revision)
            .join(', '),
      )
    )
      return
    replaced.forEach((i) => drafts.delete(i))
    profiles = next
    render()
    notice(
      'Imported ' +
        incoming.length +
        ' profiles. The highest revision of each ID is active.',
    )
  })

function openPanel(target) {
  if (target.hidden) return
  const panel = target.closest('.panel') || target.querySelector('.panel')
  if (panel) panel.open = true
  return panel
}

function visitSection(hash) {
  const target = $(hash.slice(1))
  if (!target) return
  const panel = openPanel(target)
  if (!panel) return
  if (target === $('project')) return jumpEditor()
  if (target === $('diagram')) {
    const block = $('blocks').querySelector('[aria-pressed=true]')
    if (block) {
      block.focus({ preventScroll: true })
      block.scrollIntoView({ block: 'center' })
      return
    }
  }
  panel.scrollIntoView()
  panel.querySelector('summary').focus({ preventScroll: true })
}

for (const link of document.querySelectorAll('.sections a')) {
  link.addEventListener('click', (event) => {
    if (event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return
    event.preventDefault()
    if (location.hash !== link.hash) history.pushState(null, '', link.hash)
    visitSection(link.hash)
  })
}
window.addEventListener('hashchange', () => visitSection(location.hash))
render()
const controls = ['open', 'save', 'load', 'export']
controls.forEach((id) => ($(id).disabled = true))
await attempt(async () => {
  files = await import('./files.mjs')

  const [standard] = await Promise.all([
    files.standardLibrary(),
    ...Object.keys(boards).map(async (id) => {
      try {
        pcbs[id] = packedBoard(await loadBoard(id))
      } catch (error) {
        console.warn(error.message)
      }
    }),
  ])
  inspect(design, standard)
  profiles = standard
  render()
})
if (files) controls.forEach((id) => ($(id).disabled = false))
else {
  // A partial static checkout can still edit the model's bundled examples.
  const { example } = await import('./examples/index.mjs')
  profiles = (await example()).profiles
  render()
  notice(
    'File tools are unavailable. Use Save raw YAML to keep your edits and reload to retry.',
  )
}

let showBoard
function inventory() {
  return (showBoard ??= mountInventory($('inventory')))
}
$('internals').ontoggle = () => {
  if ($('internals').open) inventory()
}
syncStack = mountStack(
  () => profiles,
  replaceDesign,
  (id) => inventory()(id),
)
syncStack(design)

// Keep existing bookmarks working. All designs, including linked ones, use the library files.
const params = new URLSearchParams(location.search)
const linked = new Map([
  [
    'pico',
    params.get('card') === 'sdio'
      ? 'pico-oled-sdio.yaml'
      : 'pico-oled-spi.yaml',
  ],
  ['wired', 'wired-r9.yaml'],
  ['compute', 'compute.yaml'],
  ['stack', 'twin-stack.yaml'],
  ['usb', 'usb.yaml'],
])
const example = params.get('example')
if (linked.has(example))
  await attempt(async () => {
    if (example === 'wired' && params.get('view') === 'results') {
      const response = await fetch(new URL('./verification/wired-r9-recorded.yaml', import.meta.url))
      if (!response.ok) throw Error('Could not open the saved bench report.')
      if (!replaceDesign(await files.readDesign(await response.blob()))) return
    } else if (!(await openReference(linked.get(example)))) return
    if (example === 'wired') visitSection('#verify')
    else if (example === 'compute') explorer.compute()
    else if (example === 'usb' || params.get('view') === 'usb') explorer.usb()
    else if (example === 'stack' && params.get('view') === 'codec')
      explorer.bus('bay2h1Local')
    else openPanel($('ports')).scrollIntoView()
  })

// A new tab keeps the user's existing project and drafts intact.
const guideToken = params.get('guide')
if (files && window.opener && guideToken && /^\d+(-\d+){3}$/.test(guideToken)) {
  const parent = window.opener
  const expire = () => window.removeEventListener('message', receive)
  function receive(event) {
    if (event.source !== parent || event.origin !== location.origin ||
        event.data?.kind !== 'guide-design' || event.data.token !== guideToken ||
        !(event.data.file instanceof Blob)) return
    expire()
    history.replaceState(null, '', location.pathname)
    attempt(async () => {
      if (replaceDesign(await files.readDesign(event.data.file))) {
        if (event.data.returnToWizard === true) {
          const use = document.createElement('button')
          use.id = 'return-to-wizard'
          use.textContent = 'Use in wizard'
          use.onclick = () => attempt(async () => {
            if (broken(PROJECT)) throw Error('Fix the hardware YAML first.')
            if (parent.closed) throw Error('The wizard was closed. Save the design instead.')
            const copy = portableDesign(design, profiles, { ...pcbs, ...savedBoards })
            const file = await files.writeDesign(copy)
            parent.postMessage({ kind: 'wizard-edits', token: guideToken, file }, location.origin)
            use.remove()
            notice('Sent to the wizard. Return to the wizard tab to continue.')
            parent.focus()
          })
          $('save').before(use)
        }
        visitSection($('pin-audit').hidden ? '#project' : '#pin-audit')
      }
    })
  }
  window.addEventListener('message', receive)
  setTimeout(expire, 60000)
  parent.postMessage({kind: 'guide-ready', token: guideToken}, location.origin)
}
