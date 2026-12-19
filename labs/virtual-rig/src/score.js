// Adapt the workbench to the shared transport and eight named MIDI outputs.
// Its original 24 ms look-ahead uses a monotonic clock even when another tab
// owns the monitor. The adapter never opens a device.
function enable() {
  if (!ctx) {
    ctx = {state:'running', get currentTime() { return performance.now()/1000 }}
    anchor = ctx.currentTime + 0.015 - S.time[0] / Hz
    audio = {
      send([, , track, port, status, a, b], when) {
        if (port !== 5) window.rigPost?.({type:'track', track, bytes:[status,a,b],
          due: performance.timeOrigin + when * 1000})
      },
      kill() { window.rigPost?.({type:'flush'}) }
    }
  }
}

const apcKeys = new Map()
const historyPeaks = new Float32Array(54)
let lastLevel = 74
function meter() {
  const canvas = $('scope'), pen = canvas.getContext('2d')
  pen.clearRect(0,0,380,86)
  pen.fillStyle = '#78f3cd'
  historyPeaks.forEach((v,i) => {
    const h = Math.max(1, Math.min(42,v * 48))
    pen.fillRect(i*7,43-h,4,h*2)
  })
}
function attachRig() {
  window.scoreRig = {
    tick:flush, snapshot:surfaceSnapshot, edit:surfaceEdit,
    command(op) {
      if (['play','stop','dub'].includes(op)) $(op).click()
    },
    scene(n) {
      sceneEdit = n
      request(1,0,n,S.time[3] ? 1 : 0)
      follow = true
      if (!S.time[3]) slot = S.heads[track][0]
      draw()
      toast('Scene ' + letters[n] + (S.time[3] ? ' · next bar' : ''))
    },
    panic() {
      apcKeys.clear()
      stop()
      $('panic').click()
    },
    update(rig) {
      $('volume').value = rig.master
      $('sound').innerHTML = icon(rig.master ? 'speaker' : 'silent')
      $('captureStatus').textContent = rig.capture ? 'APC keys → record' : 'APC capture off'
      if (rig.master) lastLevel = rig.master
      if (!rig.owner) historyPeaks.fill(0)
    },
    levels(peaks) {
      historyPeaks.copyWithin(0,1)
      historyPeaks[53] = Math.max(peaks[7],peaks[8]) / 32768
    },
    input({bytes:[st,a,b],source}) {
      enable()
      flush()
      const key = source + '/' + a
      const on = (st & 240) === 144 && b
      const held = apcKeys.get(key)
      const tr = held?.tr ?? track
      const arp = held?.arp ?? (arpOn && (st & 240) !== 176)
      if (on) apcKeys.set(key, {tr, arp, source, a})
      else if ((st & 240) !== 176) apcKeys.delete(key)
      // Direct monitoring is a separate cable on the patchbay.
      if (recordRoute === 0) send('in',0,tr,st,a,b,source)
      if (arp) send('in',1,tr,st,a,b,source)
      if (S.time[6] >= 0) viewDirty = true
    },
    release(source) {
      for (const held of apcKeys.values()) if (held.source === source)
        this.input({source,bytes:[128,held.a,0]})
    }
  }
  window.rigPost?.({type:'ready'})
}

// APC pages observe the same score that drives the workbench. Expose one
// 16-step window per current pattern. A recorded pass never becomes a gate.
function surfaceSnapshot() {
  if (S.stats[11] !== S.rows.length) action('state')
  return window.ApcBridge.scoreView(S)
}

function surfaceEdit(a) {
  flush()
  const valid = (v,lo,hi) => Number.isInteger(v) && v>=lo && v<=hi
  const {track:t,slot:s,step:n} = a
  if (a.type==='tempo') {
    if (!valid(a.bpm,20,300)) return false
  } else if (a.type==='launch') {
    if (!valid(t,-1,7) || !valid(s,0,7)) return false
  } else if (!valid(t,0,7)) return false
  if (a.type==='step' && (!valid(n,0,15) || !valid(a.pitch,-1,127) || !valid(a.velocity,1,127) ||
      !valid(a.gate,1,1600) || !valid(a.chance,0,100))) return false
  if (a.type==='mix' && (!valid(a.swing,0,95) || !valid(a.transpose,-48,48))) return false
  // The bridge checks row identity and keeps nudge, channel, repeats and
  // fractional gates. Every accepted edit goes through the normal save log.
  const commands = window.ApcBridge.scoreCommands(S,a)
  if (!commands) return false
  if (a.type==='transport') enable()
  for (const [op,...values] of commands) {
    if (!values.every(Number.isSafeInteger) || send(op,...values)[0]>=3) return false
  }
  if (a.type==='step' || a.type==='transport' || (a.type==='launch' && t>=0)) {
    select(t,S.heads[t][0],true)
    if (a.type==='step') {
      stepAt = n
      page = Math.floor(n/columns)
      rowId = a.pitch<0 ? 0 : S.result[1]
    }
  }
  draw()
  return true
}
