import { portExplorer } from './ports/panel.mjs'
import {
  hardware,
  packedBoard,
  portableDesign,
  unpackDesign,
} from './model/hardware.mjs'
import { buildStack } from './stack.mjs'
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
  syncStack?.(design)
  const check = inspect(design, profiles)
  const view = assemblyView(design, () => render())
  const target =
    selectedProfileMissing() ||
    check.issues.some((i) =>
      ['missing-primary', 'invalid-primary'].includes(i.code),
    )
  $('name').value = design.name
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
    ? 'Incomplete draft'
    : design.stack
      ? 'Wiring checks clear · hardware untested'
      : 'Draft · unchecked'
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
      head.append(node('small', cpu.ref + ' · ' + cpu.platform + ' · A0 draft'))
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
      if (p.ports.some((port) => port.address))
        details.append(
          node(
            'p',
            'An I²C address tells the board which device should respond. Editing a fixed address describes different hardware. It cannot change the fitted display.',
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
  if (h.review.length && !check.incomplete) {
    $('status').textContent = 'Review board differences · hardware untested'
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
  const instance = c?.id || 'No block'
  const context = shared
    ? shared.name + ' · ' + shared.id + ' r' + shared.revision
    : c
      ? 'Missing profile · ' + c.profile
      : design.name
  $('context-title').textContent =
    (project ? 'Design YAML' : 'Profile YAML') + ' · ' + instance
  $('context-profile').textContent =
    (matches ? '' : 'Editing another profile · ') + context
  $('context').title =
    $('context-title').textContent + ' · ' + $('context-profile').textContent
  $('to-block').disabled = !c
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
    ? design.components.map((c) => c.id).join(' · ')
    : [
        profile.name,
        ...profile.ports.map((port) =>
          port.address?.fixed ? hex(port.address.fixed) : port.id,
        ),
      ].join(' · ')
  $('preview').textContent = preview ? 'Preview · ' + preview : 'Empty design'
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
$('to-editor').onclick = jumpEditor
$('to-block').onclick = () => {
  openPanel($('blocks'))
  const block = $('blocks').querySelector('[aria-pressed=true]')
  block?.focus({ preventScroll: true })
  block?.scrollIntoView({ block: 'center' })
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
  resetAssembly()
  explorer.reset()
  if (next.buses.length > 12) {
    $('pd-stack').open = !!next.stack
    for (const id of ['blocks', 'groups', 'checklist', 'handoff', 'source'])
      $(id).closest('.panel').open = false
    $('wiring').closest('.panel').open = true
  }
  changeDesign(next, next.primary, true)
  $('ports').open = true
  if (restored.length)
    notice('Restored embedded profiles · ' + restored.join(', '))
  return true
}
$('open').onclick = () =>
  pick(async (file) => {
    if (replaceDesign(await files.readDesign(file))) $('ports').scrollIntoView()
  })

async function referenceAsset(file) {
  const res = await fetch(new URL('./designs/' + file, import.meta.url))
  if (!res.ok) throw Error('Could not open ' + file + '.')
  return res
}
let references
$('references').ontoggle = async () => {
  if (!$('references').open || references) return
  $('description').textContent = 'Loading reference designs…'
  try {
    const list = await (await referenceAsset('index.json')).json()
    if (
      !Array.isArray(list) ||
      !list.length ||
      list.some(
        (r) =>
          !r.name ||
          !r.description ||
          !/^[-a-zA-Z0-9_.]+[.]ya?ml$/.test(r.file),
      )
    )
      throw Error('No valid reference designs found.')
    references = list
    const select = $('reference')
    select.replaceChildren(
      ...list.map(
        (r) =>
          new Option(
            r.file === 'sdio.yaml' && !r.name.includes('SDIO')
              ? 'SDIO · ' + r.name
              : r.name,
            r.file,
          ),
      ),
    )
    select.onchange = () =>
      ($('description').textContent = list[select.selectedIndex].description)
    select.onchange()
    select.disabled = $('load-reference').disabled = false
  } catch (e) {
    $('description').textContent = e.message + ' Close and reopen to retry.'
  }
}
$('load-reference').onclick = () =>
  attempt(async () => {
    const file = $('reference').value
    const response = await referenceAsset(file)
    if (file !== $('reference').value) return
    if (replaceDesign(await files.readDesign(await response.blob()))) {
      if (file === 'usb.yaml') explorer.usb()
      else {
        openPanel($('blocks'))
        $('diagram').scrollIntoView()
      }
    }
  })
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
  if (target.id === 'ports' && target.hidden) {
    $('port-intro').scrollIntoView()
    return
  }
  const panel = target.closest('.panel') || target.querySelector('.panel')
  if (panel) panel.open = true
  return panel
}

function visitSection(hash) {
  const target = $(hash.slice(1))
  if (!target) return
  const panel = openPanel(target)
  if (target === $('guide')) target.open = true
  if (!panel) return
  const destination = target === $('guide') ? target : panel
  destination.scrollIntoView()
  destination.querySelector('summary').focus({ preventScroll: true })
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
    'File tools unavailable. Editing bundled examples only. Use Save raw YAML for each document or reload with files.mjs installed.',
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
  (next) => {
    if (replaceDesign(next)) {
      openPanel($('blocks'))
      $('ports').scrollIntoView()
    }
  },
  (id) => inventory()(id),
)
syncStack(design)

function openPico(kind) {
  return attempt(async () => {
    const input = await referenceAsset(
      'pico-oled-' + (kind === 'sdio' ? 'sdio' : 'spi') + '.yaml',
    )
    if (replaceDesign(await files.readDesign(await input.blob())))
      $('ports').scrollIntoView()
  })
}
$('open-pico').onclick = () => openPico($('start-card').value)
$('open-pico').disabled = !files || !profiles.some((p) => p.id === 'pico2')
function openCompute() {
  attempt(() => {
    const { design: sample } = buildStack(
      { base: 'baseTwo', sd: true, bays: [['compute', 'ui'], ['audio']] },
      profiles,
    )
    sample.name = 'Compute A0 · Four RP2350A processors, UI and Audio'
    if (replaceDesign(sample)) explorer.compute()
  })
}
$('open-compute').onclick = openCompute
$('open-compute').disabled = !profiles.some((p) => p.id === 'compute')
function openTwin() {
  attempt(() => {
    const { design: sample } = buildStack(
      {
        base: 'baseTwo',
        sd: true,
        bays: [
          ['processing', 'ui'],
          ['audio', 'led'],
        ],
      },
      profiles,
    )
    sample.name = 'Twin stacks · Processing, UI, Audio and LED'
    if (replaceDesign(sample)) $('ports').scrollIntoView({ block: 'start' })
  })
}
$('open-twin').onclick = openTwin
$('open-twin').disabled = !profiles.some((p) => p.id === 'baseTwo')
const params = new URLSearchParams(location.search)
if (params.get('example') === 'pico') await openPico(params.get('card'))
if (params.get('example') === 'compute') openCompute()
if (params.get('example') === 'stack') {
  openTwin()
  if (design.stack && params.get('view') === 'usb') explorer.usb()
  if (design.stack && params.get('view') === 'codec')
    explorer.bus('bay2h1Local')
}

if (params.get('example') === 'usb')
  await attempt(async () => {
    const input = await referenceAsset('usb.yaml')
    if (replaceDesign(await files.readDesign(await input.blob())))
      explorer.usb()
  })
