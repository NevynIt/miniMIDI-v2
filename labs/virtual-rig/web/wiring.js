// Adapt Patchbay's diagram() to the two matrices. Each editable cell remains
// the single control for its connection, both in the grid and on the diagram.
import { inputs, slots, buses, available, stripName } from './model.js'

function wiremap(table, rig, midi) {
  const box = document.createElement('div')
  box.className = 'wiremap'
  box.hidden = true
  const players = rig.players.flatMap((p,i)=>p ? [i] : [])
  const sources = midi ? inputs.map((_,k)=>k) : [...players,5,6]
  const sinks = midi ? players : buses.map((_,i)=>i)
  const rows = Math.max(sources.length,sinks.length)
  const svg = document.createElementNS('http://www.w3.org/2000/svg','svg')
  svg.setAttribute('viewBox','0 0 200 '+rows*46)
  svg.style.height = (rows*46)+'px'
  svg.setAttribute('preserveAspectRatio','none')
  svg.setAttribute('aria-hidden','true')
  box.append(svg)
  let from = null
  const cell = (a,b) => table.querySelector(midi ?
    '[data-input="'+a+'"][data-row="'+b+'"]' :
    '[data-row="'+a+'"][data-bus="'+b+'"]')
  const side = (name,list) => {
    const column = document.createElement('div')
    column.className = name
    box.append(column)
    return list.map(id=>{
      const b = document.createElement('button')
      column.append(b)
      b.dataset.port = id
      b.textContent = midi && name==='from' ? inputs[id] :
        !midi && name==='to' ? buses[id] : slots[id]+' '+stripName(rig,id)
      b.title = b.textContent
      return b
    })
  }
  const left = side('from',sources)
  const right = side('to',sinks)
  function draw() {
    const lines = []
    left.forEach((b,i)=>{
      const a = sources[i]
      b.setAttribute('aria-pressed',from===a)
      sinks.forEach((target,j)=>{
        const button = cell(a,target)
        if (button?.getAttribute('aria-pressed')!=='true') return
        const y = i*46+23, z = j*46+23
        const opacity = from===null || from===a ? 1 : .22
        lines.push(`<path opacity="${opacity}" stroke="${button.style.getPropertyValue('--hue')}" d="M0 ${y} C100 ${y} 100 ${z} 200 ${z}"/>`)
      })
    })
    svg.innerHTML = lines.join('')
    right.forEach((b,i)=>{
      const target = sinks[i]
      b.disabled = from===null || (!midi && !(available(from) & (1<<target)))
      b.setAttribute('aria-pressed',!b.disabled && cell(from,target).getAttribute('aria-pressed')==='true')
    })
  }
  left.forEach((b,i)=>{
    b.draggable = true
    b.ondragstart = e=>{
      from = sources[i]
      e.dataTransfer.setData('text/plain',b.textContent)
      draw()
    }
    b.onclick = ()=>{ from = from===sources[i] ? null : sources[i]; draw() }
  })
  right.forEach((b,i)=>{
    b.ondragover = e=>e.preventDefault()
    b.onclick = b.ondrop = e=>{
      e.preventDefault()
      if (from!==null) cell(from,sinks[i])?.click()
      from = null
      draw()
    }
  })
  table.parentNode.after(box)
  return visible=>{
    table.parentNode.hidden = visible
    box.hidden = !visible
    if (visible) draw()
  }
}

export function diagrams(rig,visible) {
  const maps = Array.from(document.querySelectorAll('.matrix'),(table,i)=>wiremap(table,rig,i===0))
  const toggle = document.querySelector('#diagram')
  const hint = document.querySelector('.heading p')
  const redraw = ()=>{
    toggle.textContent = visible ? 'Matrix' : 'Wiring'
    hint.textContent = visible ? 'Drag a source to a destination or select each in turn. Repeat to disconnect.' :
      'Click a crosspoint to connect or disconnect a cable.'
    maps.forEach(map=>map(visible))
  }
  toggle.onclick = ()=>{ visible = !visible; redraw() }
  return {redraw, get visible() { return visible }}
}
