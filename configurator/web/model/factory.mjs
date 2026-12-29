// Fixed profile-dependent parts of the stack recipe. Keep this small reference
// independent of editable user profiles. The replay compares every module to standard.zip.
import { stackGraph, expansionNames } from './stack-graph.mjs'

const common = {clock:['GP12','GP13'], receive:['GP8','GP9','GP10','GP11']}
const peers = {processing:common, cv:common, trs:common,
  wireless:{clock:['GP4','GP5'], receive:['GP16','GP6','GP7','GP15']}}
const cards = {
  processing:{sck:'GP18',mosi:'GP19',miso:'GP16',cs:'GP17'},
  wireless:{sck:'GP12',mosi:'GP11',miso:'GP13',cs:'GP10'},
}
function reference(stack) {
  const profiles = ['base','baseTwo','compact','sd','rootMux','mux','eeprom',
    'codec','oled','pixel','lane',...Object.keys(expansionNames)].map(id => ({
      id, revision:1, extensions:{backplane:peers[id]},
      wiring:{routes:cards[id] ? [{id:'localCard',pins:cards[id]}] : []},
    }))
  return stackGraph(stack,profiles).design
}

// Older examples predate the stack field and use different IDs for the same paths.
function legacy(base, discovery) {
  const modules = ['processing','led','wireless','trs']
  const d = reference({base, bays:discovery ? modules.map(id => [id]) : [['audio'],['ui']]})
  const names = {
    'storage-card':'reader', 'bays-switch':'baySelect',
    bay1:'audioBranch', bay1h1Local:'audioLocal', 'bay1h1-mux':'audioMux',
    'bay1h1-id':'audioID', 'bay1h1-codec':'sound', 'bay1h1-mux-switch':'audioSelect',
    'bay1h1-id-descriptor':'audioRead','bay1h1-codec-control':'control','bay1h1-codec-audio':'pcm',
    bay2:'panelBranch',bay2h1Local:'panelLocal','bay2h1-mux':'panelMux',
    'bay2h1-id':'panelID','bay2h1-keys':'keys','bay2h1-screen':'screen',
    'bay2h1-mux-switch':'panelSelect','bay2h1-id-descriptor':'panelRead',
    'bay2h1-keys-buttons':'buttons','bay2h1-screen-display':'display',
  }
  if (discovery) {
    d.connections = d.connections.filter(c => !['input','card'].includes(c.port))
    for (const [i,id] of modules.entries()) {
      const bay = 'bay'+(i+1), part = bay+'h1-'+id
      names[bay] = bay
      names[bay+'h1Local'] = id+'Local'
      names[part] = id
      names[part+'-switch'] = id+'Switch'
      names[part+'-descriptor'] = id+'ID'
      for (let lane=0; lane<4; lane++) names[part+'-lane'+lane] = id+'D'+lane
    }
  }
  return remap(d,{components:names,buses:names,connections:names})
}

function remap(d,{components,buses,connections}) {
  const rename = (map,id) => Object.hasOwn(map,id) ? map[id] : id
  for (const c of d.components) c.id = rename(components,c.id)
  for (const b of d.buses) {
    b.id = rename(buses,b.id)
    b.controller = rename(components,b.controller)
    if (b.via) b.via.connection = rename(connections,b.via.connection)
  }
  for (const c of d.connections) {
    c.id = rename(connections,c.id)
    c.bus = rename(buses,c.bus)
    c.component = rename(components,c.component)
  }
  return d
}

export function sources(d) {
  const list = [...(d.factoryCopies ?? [])]
  if (d.stack) list.push({stack:d.stack})
  const base = d.components.find(c => c.id === 'main')?.profile
  if (['base','baseTwo','compact'].includes(base)) {
    const has = id => d.connections.some(c => c.id === id)
    if (!d.stack || (d.stack.base === base && d.stack.sd &&
        d.stack.bays[0][0] === 'audio' && d.stack.bays[1][0] === 'ui' &&
        has('audioSelect') && !has('bay1h1-mux-switch'))) list.push({base})
    if (!d.stack && base === 'base' && has('processingSwitch')) list.push({base,discovery:true})
  }
  return list
}

// Cache only immutable reference graphs. Always compare against live endpoints.
const cache = new Map()
export function factoryPath(d,id,signal,key,endpoint) {
  for (const source of sources(d)) {
    if (source.connections && !Object.values(source.connections).includes(id)) continue
    const token = JSON.stringify(source)
    if (!cache.has(token)) {
      let ref
      try {
        ref = source.stack ? reference(source.stack) : legacy(source.base,source.discovery)
      } catch {
        // Unknown/invalid saved recipe. Leave the user's editable graph intact.
      }
      if (cache.size >= 16) cache.delete(cache.keys().next().value)
      cache.set(token,ref && source.connections ? remap(ref,source) : ref)
    }
    const ref = cache.get(token)
    if (ref && key && key === endpoint(ref,id,signal)) return true
  }
  return false
}
