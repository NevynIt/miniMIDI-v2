// Closed, executable schemas. Errors name the first invalid field.
export function requireThat(ok, path, expected) {
  if (!ok) throw new TypeError(path + ': expected ' + expected)
}
const check = (predicate, description) => (value, path) =>
  requireThat(predicate(value), path, description)
const text = check(v => typeof v === 'string' && v.trim(), 'nonblank text')
const id = check(v => typeof v === 'string' && /^[A-Za-z][A-Za-z0-9_-]*$/.test(v), 'identifier')
const revision = check(v => Number.isSafeInteger(v) && v > 0, 'positive integer')
const one = (...values) => check(v => values.includes(v), values.join(' or '))
const record = fields => (value, path) => {
  requireThat(value && Object.getPrototypeOf(value) === Object.prototype, path, 'mapping')
  for (const key of Object.keys(value))
    requireThat(Object.hasOwn(fields, key), path + '.' + key, 'declared field')
  for (const [key, validate] of Object.entries(fields))
    validate(value[key], path + '.' + key)
}
const list = (item, min = 0) => (value, path) => {
  requireThat(Array.isArray(value) && value.length >= min, path, 'list of at least ' + min)
  const seen = new Set()
  value.forEach((v, i) => {
    const at = path + '[' + i + ']'
    item(v, at)
    const key = v.id ?? v
    requireThat(!seen.has(key), at, 'unique identifier')
    seen.add(key)
  })
}
const optional = rule => (v, path) => { if (v !== undefined) rule(v, path) }
const signals = (v, path) => {
  requireThat(v && Object.getPrototypeOf(v) === Object.prototype, path, 'signal mapping')
  for (const [key, pin] of Object.entries(v)) {
    id(key, path)
    id(pin, path + '.' + key)
  }
}
const protocol = one('i2c', 'sdio', 'spi', 'i2s', 'tdm')
const pins = list(id, 1)
const address = check(v => Number.isInteger(v) && v >= 8 && v <= 119, 'I²C address 8..119')
function port(v, path) {
  const fields = {id, bus: protocol}
  if (v?.bus === 'i2c' && v.role === 'controller') {
    record({...fields, role: one('controller'), native: record({sda: pins, scl: pins})})(v, path)
  } else if (v?.bus === 'i2c') {
    const rule = v.address?.choices ? {choices: list(address, 2), method: text} : {fixed: address}
    record({...fields, role: one('device'), address: record(rule), channels: optional(revision)})(v, path)
  } else if (v?.bus === 'sdio' || (v?.bus === 'tdm' && v.role === 'codec')) {
    const card = v.bus === 'sdio'
    record({...fields, role: one(card ? 'device' : 'codec'), signals: pins})(v,path)
    const required = card ? ['clk','cmd','d0','d1','d2','d3'] : ['bclk','fs','din','dout']
    requireThat(v.signals.length === required.length && required.every(k => v.signals.includes(k)),
      path + '.signals', required.join(', '))
  } else {
    record({...fields, role: one(v?.bus === 'spi' ? 'device' : v?.bus === 'tdm' ? 'peer' : 'sink'), signals: pins})(v, path)
  }
}
export const profileV1 = record({
  kind: one('hardware-profile'), version: one(1), id, revision, name: text,
  type: one('board', 'peripheral', 'platform'), source: text, ports: list(port),
  wiring: optional(record({
    pins, reserved: list(id),
    routes: list(record({id, bus: protocol, mode: one('native', 'pio'), pins: signals,
      resource: id, peerPins: optional(signals)}))
  }))
})
export const designV1 = record({
  kind: one('hardware-design'), version: one(1), name: text,
  primary: (v, path) => { if (v !== null) id(v, path) },
  components: list(record({id, profile: id, revision})),
  buses: list(record({id, type: protocol, controller: id,
    via: optional(record({connection:id, channel:check(n => Number.isSafeInteger(n) && n >= 0,'nonnegative channel')}))})),
  connections: list(record({id, bus: id, component: id, port: id, pins: signals,
    address: optional(address), peerPins: optional(signals), clock: optional(one('driver', 'follower'))})),
  groups: list(record({id, name:text, components:list(id), groups:list(id), ports:list(record({id,bus:id}))})),
  assembly: list(record({connection:id, signal:id, endpoint:text, colour:check(v => typeof v === "string","colour string"),
    connected:one(true,false), verification:one("unverified","verified","failed")})), locks: list(record({connection: id, signal: id}))
})
