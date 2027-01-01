export const standard = new URL(
  location.port === '8115'
    ? location.origin.replace(/:8115$/, ':8103') + '/standard/'
    : '/minimidi/apc-emulator/standard/',
  location.origin,
)

export function sendDesign(file, kind, fail, receive) {
  const firmware = kind !== 'guide-design'
  const url = firmware ? new URL('planner.html?plan=build', standard) : new URL('../', location.href)
  const token = crypto.getRandomValues(new Uint32Array(4)).join('-')
  url.searchParams.set(firmware ? 'handoff' : 'guide', token)
  const child = window.open(url)
  if (!child) {
    fail()
    return
  }
  let sent = false
  const stop = () => {
    clearTimeout(timer)
    window.removeEventListener('message', onMessage)
  }
  const timer = setTimeout(() => {
    stop()
    fail()
  }, 60000)
  function onMessage(event) {
    if (event.source !== child || event.origin !== url.origin || event.data?.token !== token) return
    if (!sent && event.data.kind === (firmware ? 'designer-ready' : 'guide-ready')) {
      sent = true
      clearTimeout(timer)
      child.postMessage({ kind, token, file, returnToWizard: !!receive }, url.origin)
      if (!receive) stop()
    } else if (
      sent &&
      receive &&
      event.data.kind === 'wizard-edits' &&
      event.data.file instanceof Blob
    ) {
      stop()
      receive(event.data.file)
    }
  }
  window.addEventListener('message', onMessage)
  return stop
}
