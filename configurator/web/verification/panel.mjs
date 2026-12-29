import {
  applyMeasurement,
  confirmLeads,
  diagnosticPlan,
  importReport,
  manualCheck,
  observations,
} from './model.mjs'
import { identify, measure } from './serial.mjs'

const element = (tag, text, cls) => {
  const item = document.createElement(tag)
  if (text) item.textContent = text
  if (cls) item.className = cls
  return item
}
const labels = { oled: 'OLED', tdm: 'Two-way TDM', manual: 'Observation' }
const outcomes = {
  acknowledged: 'I²C writes accepted',
  passed: 'Passed',
  failed: 'Failed',
}
const origins = {
  operator: 'Manual',
  serial: 'Serial',
  report: 'Imported report',
}

function resultRow(result) {
  const item = element('div', null, 'verification-result ' + result.result)
  item.append(
    element('strong', labels[result.test] + ' · ' + outcomes[result.result]),
    element('p', result.detail),
    element(
      'small',
      result.component +
        ' · ' +
        origins[result.source] +
        ' · ' +
        new Date(result.at).toLocaleString() +
        (result.disabled ? ' · Disabled for firmware planning' : ''),
    ),
  )
  return item
}

export function mountVerification(root) {
  const status = element('p')
  status.setAttribute('role', 'status')
  const content = element('fieldset')
  root.append(content, status)
  let ports = {},
    busy = false,
    focus,
    context
  function reset() {
    ports = {}
    focus = undefined
    status.textContent = ''
  }
  function render(input) {
    if (context?.d !== input.d) status.textContent = ''
    context = input
    const { d, check, disabled, commit } = input
    const current = () =>
      context.d === d && context.check === check && !context.disabled
    const results = observations(d, check)
    const tests = diagnosticPlan(d, check)
    content.replaceChildren()
    content.disabled = busy || disabled
    const save = (next) => {
      if (!current()) throw Error('The design changed. Repeat this check.')
      commit(next)
    }
    function button(label, fn, blocked = false) {
      const btn = element('button', label)
      btn.type = 'button'
      btn.disabled = blocked
      btn.onclick = async () => {
        if (busy || !current()) return
        status.textContent = ''
        busy = content.disabled = true
        try {
          await fn()
        } catch (e) {
          status.textContent =
            e.name === 'NotFoundError' ? 'No port selected.' : e.message
        } finally {
          busy = false
          content.disabled = context.disabled
        }
      }
      return btn
    }
    const bar = (...nodes) => {
      const row = element('div', null, 'verify-actions')
      row.append(...nodes)
      return row
    }
    if (!d.components.length) {
      content.append(
        element(
          'p',
          'Open a design or choose a primary board in Library to check its components.',
        ),
      )
      return
    }
    if (disabled)
      content.append(
        element('p', 'Repair the YAML draft before recording a check.'),
      )
    if (results.length) {
      const heading = element('h3', 'Saved results')
      content.append(heading, ...results.map(resultRow))
      const handoff = document.getElementById('handoff')
      const summary = element('details')
      summary.append(
        element(
          'summary',
          'Hardware checks · ' +
            results.length +
            ' recorded · ' +
            results.filter((r) => r.result === 'failed').length +
            ' failed',
        ),
        ...results.map(resultRow),
      )
      handoff.querySelector('[data-verification]')?.remove()
      summary.dataset.verification = ''
      handoff.firstElementChild.after(summary)
    }

    if (tests.length) {
      content.append(
        element('h3', 'Wired R9 · USB diagnostics'),
        element(
          'p',
          'Load the temporary diagnostic on each board. Select its USB serial port to read its identity. Only the test buttons drive the declared pins.',
        ),
      )
      if (navigator.serial)
        content.append(
          element(
            'p',
            'Identify Alpha for the display. For TDM, identify Charlie too.',
          ),
        )
      const info = element('details')
      info.append(
        element('summary', 'Load the diagnostic in RAM'),
        element(
          'p',
          'Use these builds only on the matching Wired R9 boards. Put one board at a time in BOOTSEL and copy its UF2 to the USB drive. The program runs until reset. It leaves the installed firmware in flash.',
        ),
      )
      for (const [role, name] of [
        ['A', 'Alpha · WeAct RP2350B'],
        ['C', 'Charlie · YD-RP2040'],
      ]) {
        const a = element('a', name + ' · RAM UF2')
        a.href = new URL('./h28-' + role + '.uf2', import.meta.url)
        a.download = 'h28-' + role + '.uf2'
        info.append(a)
      }
      content.append(info)
      if (navigator.serial) {
        const choices = bar()
        for (const [role, name] of [
          ['A', 'Alpha'],
          ['C', 'Charlie'],
        ]) {
          if (role === 'C' && !tests.some((t) => t.id === 'tdm')) continue
          const port = ports[role]
          choices.append(
            button(
              port ? name + ' · identified' : 'Identify ' + name,
              async () => {
                const device = await identify(navigator.serial, role)
                if (!current()) return
                ports[role] = device
                status.textContent =
                  name + ' replied. The port is closed until you run a check.'
                render(input)
              },
            ),
          )
        }
        if (Object.keys(ports).length)
          choices.append(
            button('Forget ports', () => {
              ports = {}
              render(input)
            }),
          )
        content.append(choices)
      } else {
        content.append(
          element(
            'p',
            'This browser cannot open a USB serial port here. Use a desktop browser with Web Serial over HTTPS, or import a report from the bench.',
          ),
        )
      }
      for (const t of tests) {
        const oled = t.id === 'oled'
        const card = element('div', null, 'verify-test')
        card.append(
          element('h4', labels[t.id] + ' · ' + t.component),
          element(
            'p',
            oled
              ? 'Alpha drives SDA on GP36 and SCL on GP37 at address 0x3C. Look for a bright half and an outlined half for ten seconds.'
              : 'Alpha sends the clock on GP8 and frame sync on GP9. GP4 carries data to Charlie and GP5 carries it back. The test exchanges 128 frames each way at low speed.',
          ),
        )
        if (!t.ready)
          card.append(
            button('I checked these wires', () => save(confirmLeads(d, t))),
          )
        if (t.blocked) card.append(element('p', t.problem))
        if (navigator.serial) {
          if (t.ready && !t.problem && (!ports.A || (!oled && !ports.C)))
            card.append(
              element(
                'p',
                oled
                  ? 'Identify Alpha to enable this test.'
                  : 'Identify both boards to enable this test.',
              ),
            )
          const btn = button(
            oled ? 'Show OLED pattern' : 'Test TDM link',
            async () => {
              status.textContent =
                'Checking board identity and running the test…'
              const reading = await measure(ports, t.id, current)
              focus = t.component
              save(applyMeasurement(d, check, reading))
              const last = observations(context.d, context.check).find(
                (r) => r.test === t.id,
              )
              status.textContent = last?.detail ?? 'Check the current design.'
            },
            !!t.problem || !ports.A || (!oled && !ports.C),
          )
          card.append(btn)
        }
        content.append(card)
      }
      const file = element('input')
      file.type = 'file'
      file.accept = '.json'
      file.hidden = true
      file.onchange = async () => {
        const report = file.files[0]
        if (!report) return
        try {
          if (report.size > 8192)
            throw Error('Choose a Wired R9 report under 8 KiB.')
          save(importReport(d, check, JSON.parse(await report.text())))
          status.textContent =
            'Imported past measurements. No hardware was contacted.'
        } catch (e) {
          status.textContent = e.message
        }
        file.value = ''
      }
      const choose = element('button', 'Import diagnostic report')
      choose.type = 'button'
      choose.onclick = () => file.click()
      content.append(file, choose)
    } else {
      content.append(
        element(
          'p',
          'Record what you observe on the device. Automatic tests are available for the declared Wired R9 display and TDM connections.',
        ),
      )
    }

    const select = element('select')
    select.id = 'observed-part'
    const label = element('label', 'Component')
    label.htmlFor = select.id
    for (const c of d.components)
      select.add(
        new Option(
          c.id + ' · ' + (check.resolved.get(c.id)?.name ?? c.profile),
          c.id,
        ),
      )
    select.value = d.components.some((c) => c.id === focus)
      ? focus
      : (d.primary ?? d.components[0].id)
    const notes = element('input')
    notes.type = 'text'
    notes.id = 'observed-detail'
    notes.maxLength = 240
    const description = element('label', 'What did you observe?')
    description.htmlFor = notes.id
    const disable = element('input')
    disable.type = 'checkbox'
    const exclude = element('label')
    exclude.append(disable, 'If it fails, leave it out of firmware planning.')
    const record = (outcome) => {
      focus = select.value
      save(
        manualCheck(
          d,
          check,
          select.value,
          outcome,
          notes.value,
          disable.checked,
        ),
      )
      status.textContent = outcome
        ? 'Observation recorded. Save the design to keep it.'
        : 'Observation cleared.'
    }
    const clear = button('Clear observation', () => record(null))
    select.onchange = () => {
      const saved = results.find(
        (r) => r.test === 'manual' && r.component === select.value,
      )
      notes.value = saved?.detail ?? ''
      disable.checked = !!saved?.disabled
      clear.disabled = !saved
    }
    select.onchange()
    content.append(
      element('h3', 'Manual check'),
      element(
        'p',
        'Record a functional test separately from the wiring. A display can answer on I²C while its screen stays dark.',
      ),
      label,
      select,
      description,
      notes,
      exclude,
      bar(
        button('Passed', () => record('passed')),
        button('Failed', () => record('failed')),
        clear,
      ),
    )
  }
  return { render, reset }
}
