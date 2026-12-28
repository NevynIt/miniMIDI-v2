'use strict'
const get = id => document.getElementById(id)
const search = document.querySelector('input[type=search]')
const sections = [...document.querySelectorAll('main section')]
const results = get('results')
const popup = get('popup')
const automatic = get('auto')
let trigger
let restoring = false
function closePreview(restore = false) {
  if (!trigger) return
  const previous = trigger
  previous.setAttribute('aria-expanded', 'false')
  popup.hidden = true
  trigger = null
  if (restore) {
    restoring = true
    previous.focus({preventScroll:true})
    restoring = false
  }
}
function preview(anchor) {
  if (restoring || trigger === anchor) return
  closePreview()
  trigger = anchor
  anchor.setAttribute('aria-expanded','true')
  const entry = get(anchor.hash.slice(1))
  popup.querySelector('strong').textContent = entry.dataset.title
  popup.querySelector('p').textContent = entry.querySelector('.preview').textContent
  popup.querySelector('div').replaceChildren(entry.querySelector('.related').cloneNode(true))
  popup.lastElementChild.href = anchor.hash
  popup.hidden = false
  const rect = anchor.getBoundingClientRect()
  popup.style.left = Math.max(4,Math.min(rect.left,innerWidth-popup.offsetWidth-6))+'px'
  const top = rect.bottom + popup.offsetHeight < innerHeight ? rect.bottom : rect.top-popup.offsetHeight
  popup.style.top = Math.max(4,top)+'px'
}
for (const a of document.querySelectorAll('.term')) {
  a.setAttribute('aria-haspopup','dialog')
  a.setAttribute('aria-expanded','false')
  a.setAttribute('aria-controls','popup')
  a.onmouseenter = a.onfocus = () => { if (automatic.checked) preview(a) }
  a.onclick = event => {
    if (!automatic.checked || event.ctrlKey || event.metaKey) return
    event.preventDefault()
    preview(a)
    popup.querySelector('button').focus({preventScroll:true})
  }
  a.onkeydown = event => {
    if (trigger === a && event.key === 'Tab' && !event.shiftKey) {
      event.preventDefault()
      popup.querySelector('button').focus({preventScroll:true})
    }
  }
}
popup.querySelector('button').onclick = () => closePreview(true)
popup.querySelector('button').onkeydown = event => {
  if (event.key === 'Tab' && event.shiftKey) {
    event.preventDefault()
    closePreview(true)
  }
}
document.addEventListener('keydown', e => {
  if (e.key === 'Escape') closePreview(true)
})
for (const name of ['pointerdown','focusin']) {
  document.addEventListener(name, e => {
    if (trigger !== e.target && !popup.contains(e.target)) closePreview()
  })
}
automatic.onchange = () => closePreview()
function navigate() {
  closePreview()
  search.value = ''
  results.hidden = true
  let target
  try { target = get(decodeURIComponent(location.hash.slice(1))) } catch {}
  if (!target?.closest('section')) target = get('start')
  const page = target.closest('section')
  if (target.matches("details")) target.open = true
  sections.forEach(s => s.hidden = s !== page)
  const current = page.id.endsWith('.hpp') ? 'headers' : page.id
  for (const a of document.querySelectorAll('nav a')) {
    if (a.hash === '#'+current) a.setAttribute('aria-current','page')
    else a.removeAttribute('aria-current')
  }
  document.title = (target.dataset.title || page.firstElementChild.textContent)+' · miniMIDI'
  target.tabIndex = -1
  target.focus({preventScroll:true})
  if (target === page && (innerWidth > 820 || !location.hash)) scrollTo(0,0)
  else target.scrollIntoView()
}
function normalize(text) {
  return text.normalize('NFC').toLowerCase().trim().replace(/\s+/g,' ')
}
const index = [...sections,...document.querySelectorAll('article')].map(node => {
  const title = node.dataset.title || node.firstElementChild.textContent
  const text = node.matches('article') ? node.textContent : title
  return {node,title,text:normalize(title+' '+text)}
})
search.oninput = () => {
  const query = normalize(search.value)
  if (!query) {
    navigate()
    search.focus()
    return
  }
  sections.forEach(s => s.hidden = true)
  results.hidden = false
  const hits = index.filter(x => x.text.includes(query))
  hits.sort((a,b) => Number(normalize(b.title).includes(query))-Number(normalize(a.title).includes(query)))
  results.firstElementChild.textContent = hits.length+' results'
  results.lastElementChild.replaceChildren(...hits.map(({node,title}) => {
    const li = document.createElement('li')
    const a = document.createElement('a')
    a.href = '#'+encodeURIComponent(node.id)
    a.textContent = title
    li.append(a)
    return li
  }))
}
window.onhashchange = navigate
document.addEventListener('click', event => {
  const a = event.target.closest('a')
  if (a?.hash && a.hash === location.hash && !event.defaultPrevented) navigate()
})
navigate()
