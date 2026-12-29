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
const protocol = one('i2c', 'sdio', 'spi', 'i2s', 'tdm', 'gpio')
const extensions = optional((value,path) => {
  // Preserve vendor metadata on round trips. No extension changes routing rules.
  requireThat(value && Object.getPrototypeOf(value) === Object.prototype, path, 'extension mapping')
  const seen = new Set()
  function visit(v) {
    if (v === null || typeof v !== 'object') {
      requireThat(typeof v !== 'number' || Number.isFinite(v), path, 'finite numbers')
      return
    }
    requireThat(!seen.has(v), path, 'metadata without aliases')
    seen.add(v)
    Object.values(v).forEach(visit)
  }
  visit(value)
})
function stack(v,path) {
  const size = v?.base === 'compact' ? 2 : 4
  record({base:one('base','baseTwo','compact'), sd:one(true,false), bays:(bays,at) => {
    requireThat(Array.isArray(bays) && bays.length === size,at,size + ' bays')
    bays.forEach((bay,i) => {
      requireThat(Array.isArray(bay) && bay.length <= 4,at+'['+i+']','up to four positions')
      bay.forEach((part,j) => id(part,at+'['+i+']['+j+']'))
    })
  }})(v,path)
}
const pins = list(id, 1)
const address = check(v => Number.isInteger(v) && v >= 8 && v <= 119, 'I²C address 8..119')
function port(v, path) {
  const fields = {id, bus: protocol}
  if (v?.bus === 'i2c' && v.role === 'controller') {
    record({...fields, role: one('controller'), native: record({sda: pins, scl: pins})})(v, path)
  } else if (v?.bus === 'i2c') {
    const rule = v.address?.choices ? {choices: list(address, 2), method: text} : {fixed: address}
    record({...fields, role: one('device'), address: record(rule), channels: optional(revision)})(v, path)
  } else if (v?.bus === 'gpio') {
    record({...fields, role:one('device'), signals:pins})(v,path)
    requireThat(v.signals.length === 1 && v.signals[0] === 'data',path + '.signals','[data]')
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
// A switch position selects a complete set of simultaneous USB paths.
const usbRole = one('device', 'host')
const usbPort = {role:usbRole, connector:text, vbus:one('input','output'), power:text, sense:optional(id)}
const usbPins = record({dp:id, dm:id})
const usbPath = record({
  id, controller:one('native','pio','disconnected'), pins:optional(usbPins), via:optional(pins)
})
function usbBoard(v, path) {
  record({
    add: optional(record({native:optional(list(usbRole,1)), socket:optional(text), pio:optional(list(usbRole,1))})),
    ports:optional(list(record({id,...usbPort}),1)),
    selector:optional(record({id, pin:id, net:id, default:one('low','high'), switches:pins})),
    modes:optional(list(record({id:one('fixed','low','high'),paths:list(usbPath,1)}),1))
  })(v,path)
  if (!v.ports) {
    requireThat(v.add && !v.modes && !v.selector,path,'additional capabilities or a complete onboard circuit')
    return
  }
  const levels = v.selector ? ['low','high'] : ['fixed']
  requireThat(v.modes?.length === levels.length && v.modes.every(m => levels.includes(m.id)),
    path+'.modes',levels.join(' and ')+' mode(s)')
  for (const mode of v.modes) {
    const at = path+'.modes.'+mode.id
    requireThat(mode.paths.length === v.ports.length && v.ports.every(p => mode.paths.some(r => r.id === p.id)),
      at,'one path per connector, including disconnected ports')
    for (const r of mode.paths) {
      requireThat(r.controller !== 'disconnected' || (!r.pins && !r.via),at,'no data path for a disconnected port')
      requireThat(r.controller !== 'pio' || r.pins,at,'a D+ / D− pair for PIO')
      requireThat(!r.via || r.via.every(s => v.selector?.switches.includes(s)),at,'declared switches')
    }
  }
}
export const profileV1 = record({
  kind: one('hardware-profile'), version: one(1), id, revision, name: text,
  type: one('board', 'peripheral', 'platform'), source: text, ports: list(port), extensions,
  usb:optional(usbBoard), usbPort:optional(record(usbPort)),
  wiring: optional(record({
    pins, reserved: list(id),
    pio: optional(list(one('i2c','spi','sdio','i2s','tdm'))),
    terminals: optional(pins), oneSwitchAtATime: optional(one(true,false)),
    tdm: optional(record({bclk:id,fs:id,data:pins})),
    routes: list(record({id, bus: protocol, mode: one('native', 'pio'), pins: signals,
      resource: id, peerPins: optional(signals)}))
  }))
})
export const designV1 = record({
  kind: one('hardware-design'), version: one(1), name: text, stack:optional(stack), extensions,
  factoryCopies: optional(list(record({
    stack:optional(stack), base:optional(one('base','baseTwo','compact')), discovery:optional(one(true)),
    components:signals, buses:signals, connections:signals
  }))),
  primary: (v, path) => { if (v !== null) id(v, path) },
  components: list(record({id, profile: id, revision,
    usbMode:optional(one('detect','low','high')),
    usb:optional(record({processor:id, controller:one('native','pio'), pins:optional(usbPins),
      connector:optional(text), power:optional(text)}))
  })),
  buses: list(record({id, type: protocol, controller: id,
    via: optional(record({connection:id, channel:check(n => Number.isSafeInteger(n) && n >= 0,'nonnegative channel')}))})),
  connections: list(record({id, bus: id, component: id, port: id, pins: signals,
    address: optional(address), peerPins: optional(signals), clock: optional(one('driver', 'follower'))})),
  groups: list(record({id, name:text, components:list(id), groups:list(id), ports:list(record({id,bus:id}))})),
  assembly: list(record({connection:id, signal:id, endpoint:text, colour:check(v => typeof v === "string","colour string"),
    factory:optional(one(true)), connected:one(true,false), verification:one("unverified","verified","failed")})), locks: list(record({connection: id, signal: id}))
})
