// A programmable route is a family of pin groups. A soldered route stays fixed.
// Pin order comes from the driver. GPIO numbers need not start on an even pin.
const layouts = {
  i2c: ['sda','scl'], spi: ['sck','mosi','miso','cs'],
  sdio: ['clk','cmd','d0','d1','d2','d3'], i2s: ['bclk','lrclk','din'],
  tdm: ['bclk','fs','data'], codec: ['bclk','fs','din','dout']
}
function run(pin,n) {
  if (!/^GP(0|[1-9]\d*)$/.test(pin)) return []
  return Array.from({length:n},(_,i) => 'GP' + (Number(pin.slice(2))+i))
}
function consecutive(tuple,keys) {
  const block = run(tuple[keys[0]],keys.length)
  return keys.every((k,i) => tuple[k] && tuple[k] === block[i])
}
export function programmable(wiring,type,pins,codec) {
  if (!wiring?.pio?.includes(type)) return false
  const keys = layouts[codec ? 'codec' : type]
  if (keys.length !== Object.keys(pins).length || !keys.every(k => pins[k])) return false
  if (type !== 'tdm') return consecutive(pins,keys)
  // Clock and data use different PIO programs. Each program needs only its own run.
  return consecutive(pins,keys.slice(0,2)) && consecutive(pins,keys.slice(2))
}

export function physicalRoutes(wiring,type) {
  if (type === 'gpio') return (wiring?.terminals ?? []).map(data => ({data}))
  if (type !== 'tdm' || !wiring?.tdm) return []
  const {bclk,fs,data} = wiring.tdm
  return data.map(pin => ({bclk,fs,data:pin}))
}

export function flexibleGroups(wiring,type,signals,assigned) {
  if (!wiring?.pio?.includes(type)) return []
  const keys = layouts[type === 'tdm' && signals.includes('din') ? 'codec' : type]
  const free = new Set(wiring.pins.filter(pin => !wiring.reserved.includes(pin)))
  function groups(names) {
    const choices = []
    for (const first of free) {
      const block = run(first,names.length)
      if (!names.every((k,i) => free.has(block[i]) && (!assigned[k] || assigned[k] === block[i]))) continue
      choices.push(Object.fromEntries(names.map((k,i) => [k,block[i]])))
    }
    return choices
  }
  if (type !== 'tdm') return groups(keys)
  const data = groups(keys.slice(2))
  return groups(keys.slice(0,2)).flatMap(clock =>
    data.filter(lane => Object.values(lane).every(pin => !Object.values(clock).includes(pin)))
      .map(lane => ({...clock,...lane})))
}
