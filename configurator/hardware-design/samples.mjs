import { Resident } from './stage-standard.mjs'
function el(tag, text = '') {
  const node = document.createElement(tag)
  node.textContent = text
  return node
}
function field(name, input) {
  const label = el('label', name + ' ')
  label.append(input)
  return label
}
function encode(text) {
  return Array.from(new TextEncoder().encode(text), (b) => b.toString(16).padStart(2, '0')).join('')
}
async function folder(port, path, show) {
  const link = new Resident(port)
  const board = await link.open()
  try {
    if (board.profile !== 'rp2040-pizero')
      throw Error('Install the PiZero resident loader from Goals first.')
    let reply = await link.ask('dir ' + encode(path))
    while (reply !== 'END') {
      if (!/^([FD] [a-f0-9]+|X )$/.test(reply)) throw Error('Unexpected directory entry.')
      if (reply[0] !== 'X') {
        const name = new TextDecoder().decode(
          Uint8Array.from(reply.slice(2).match(/../g), (b) => parseInt(b, 16)),
        )
        if (reply[0] === 'D' || /\.wav$/i.test(name)) show(name, reply[0] === 'D')
      }
      reply = await link.ask('next')
    }
  } finally {
    await link.close().catch(() => {})
  }
}
export function attachSample(box, settings, layer, changed, request, stream) {
  const group = el('fieldset')
  group.className = 'sampleMount'
  group.append(el('legend', layer ? 'Layer ' + layer + ' · microSD' : 'Shared list · microSD'))
  const status = el('p')
  status.setAttribute('role', 'status')
  const path = el('input')
  path.placeholder = 'Samples/Piano.wav'
  path.value = settings.path
  path.oninput = () => {
    settings.path = path.value
    settings.file = null
    preview.value = ''
    changed()
    describe()
  }
  const root = el('input'),
    size = el('input')
  for (const [input, key, min, max] of [
    [root, 'root', 0, 127],
    [size, 'kib', 4, 255],
  ]) {
    input.type = 'number'
    input.min = min
    input.max = max
    input.value = settings[key]
    input.oninput = () => {
      settings[key] = input.valueAsNumber
      changed()
    }
  }
  const browse = el('button', 'Browse SD over USB')
  browse.hidden = !navigator.serial
  const listing = el('div')
  let port
  const open = async (dir) => {
    browse.disabled = true
    listing.replaceChildren()
    const menu = el('select')
    menu.size = 6
    menu.setAttribute('aria-label', 'SD files')
    const pick = el('button', 'Open folder or use WAV')
    pick.disabled = true
    const base = dir ? dir + '/' : ''
    if (dir) menu.add(new Option('↑ Parent folder', dir.split('/').slice(0, -1).join('/')))
    status.textContent = 'Reading microSD…'
    try {
      port ??= await navigator.serial.requestPort()
      await folder(port, dir, (name, isFolder) => {
        const option = new Option((isFolder ? '▸ ' : '') + name, base + name)
        if (!isFolder) option.dataset.wav = '1'
        menu.add(option)
      })
      menu.onchange = () => {
        pick.disabled = menu.selectedIndex < 0
      }
      pick.onclick = () => {
        if (menu.selectedIndex < 0) return
        if (!menu.selectedOptions[0].dataset.wav) return open(menu.value)
        path.value = menu.value
        path.oninput()
        listing.replaceChildren()
      }
      menu.ondblclick = pick.onclick
      listing.append(menu, pick)
      status.textContent = (dir || 'SD root') + ' · ' + menu.options.length + ' entries'
    } catch (e) {
      port = null
      status.textContent = e.message
    } finally {
      browse.disabled = false
    }
  }
  browse.onclick = () => open('')
  const preview = el('input')
  preview.type = 'file'
  preview.accept = '.wav'
  const describe = () => {
    status.textContent = settings.file
      ? 'Browser preview · ' + settings.file.name
      : 'The board reads this path. Choose a local copy to hear the sample in the browser.'
  }
  preview.onchange = () => {
    settings.file = preview.files[0]
    if (settings.file && !path.value) settings.path = path.value = settings.file.name
    describe()
    changed()
  }
  const remove = el('button', 'Clear preview')
  remove.onclick = () => {
    preview.value = ''
    preview.onchange()
  }
  group.append(
    el(
      'p',
      'WAV keys and WAV loop preload the entire sample for four voices. WAV one-shot streams long files at their original pitch. Use mono or stereo PCM16/24, 8–96 kHz.',
    ),
    field('WAV path on card', path),
    browse,
    listing,
    field('Root MIDI note', root),
    field('Sample memory in KiB', size),
    field('Local WAV for browser preview', preview),
    remove,
    status,
  )
  describe()
  const details = el('details')
  details.append(
    el('summary', 'Prepare a WAV from SoundFont, DecentSampler or Circuit Tracks'),
    el(
      'p',
      'Render one note with the existing sampler. Download the WAV and copy it to the indicated SD path. The full bank stays on the computer. Use WAV one-shot for streaming.',
    ),
  )
  const limit = () => (stream ? 48000 : Math.min(48000, settings.kib * 512 - 16))
  const duration = el('p')
  details.append(duration)
  const describeLimit = () =>
    (duration.textContent =
      'Render up to ' +
      Math.floor(limit() / 48) +
      ' ms at 48 kHz' +
      (stream ? '.' : ' within this layer’s sample memory.'))
  size.addEventListener('input', describeLimit)
  describeLimit()
  const file = el('input'),
    tree = el('input')
  file.type = tree.type = 'file'
  file.multiple = true
  tree.webkitdirectory = true
  const programs = el('select'),
    render = el('button', 'Prepare sample'),
    save = el('a', 'Download WAV ↓'),
    source = el('p')
  programs.hidden = render.hidden = save.hidden = true
  let files
  for (const input of [file, tree])
    input.onchange = async () => {
      files = Array.from(input.files)
      programs.hidden = render.hidden = save.hidden = true
      source.textContent = 'Opening bank…'
      try {
        const data = await request('importSample', { files }).response
        programs.replaceChildren(...data.programs.map((title, i) => new Option(title, String(i))))
        programs.hidden = render.hidden = false
        source.textContent = data.source
      } catch (e) {
        source.textContent = e.message
      }
    }
  render.onclick = async () => {
    render.disabled = true
    try {
      const wav = await request('importSample', {
        files,
        index: +programs.value,
        key: settings.root,
        limit: limit(),
      }).response
      settings.file = wav
      settings.path = path.value = wav.name
      if (save.href) URL.revokeObjectURL(save.href)
      save.href = URL.createObjectURL(wav)
      save.download = wav.name
      save.hidden = false
      source.textContent = 'Save ' + wav.name + ' at the root of your SD card.'
      describe()
      changed()
    } catch (e) {
      source.textContent = e.message
    } finally {
      render.disabled = false
    }
  }
  details.append(
    field('Bank or pack', file),
    field('Folder with samples', tree),
    source,
    programs,
    render,
    save,
  )
  group.append(details)
  box.append(group)
}
