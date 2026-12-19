// Small vector front panels for the four workbenches.
const repeat = (n, fn) => Array.from({length:n}, (_,i) => fn(i)).join('')
const rect = (x,y,w,h,opacity=1,fill='currentColor',r=1.5) =>
  `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" fill="${fill}" opacity="${opacity}"/>`
const dot = (x,y,r,fill='currentColor') => `<circle cx="${x}" cy="${y}" r="${r}" fill="${fill}"/>`

export const colors = ['#7fe7c3','#ae9bfc','#ffac75','#82c8ff','#efa2dc','#fad980','#a7df75','#98e4ec','#dfb985','#ff897e']
const black = '#13171c'
export function panel(role) {
  let art = ''
  if (role === 'apc') {
    art = repeat(40,i => rect(8+i%8*11,5+Math.floor(i/8)*6,9,4.7,[1,.3,.55,.16,.9][i*9%7%5])) +
      repeat(8,i => dot(108+i%4*13,i<4?12:26,5,'#50565e') + rect(107+i%4*13,i<4?7:21,2,5)) +
      repeat(15,i => rect(8+i*9.9,39,9,21,.9,'#ebeef0')) +
      repeat(14,i => [2,6].includes(i%7) ? '' : rect(14+i*9.9,38,6,14,1,black))
  } else if (role === 'sequencer') {
    art = repeat(96,i => {
      const row = Math.floor(i/16), col = i%16
      const on = ['1000100010000100','0000100000001000','1010101010101010',
        '0100010000100011','1100100110000100','0001010000110010'][row][col] === '1'
      return rect(4+col*10,5+row*9.6,8.2,7.7,on ? 1 : .15,colors[[2,8,5,0,3,1][row]])
    }) + rect(65,1,1.3,64,1,'#fff')
  } else if (role === 'patchbay') {
    art = repeat(4,i => {
      const y = 10 + i*15, to = [2,0,3,1][i]*15+10
      return rect(5,y-4,38,8,.18) + rect(125,y-4,38,8,.18) +
        `<path d="M37 ${y} C94 ${y} 74 ${to} 131 ${to}" fill="none" stroke="${colors[i]}" stroke-width="2.2"/>` +
        dot(37,y,3,colors[i]) + dot(131,to,3,colors[i])
    })
  } else {
    art = repeat(8,i => {
      const x = 9+19.5*i, y = [14,29,25,11,30,39,22,17][i]
      return rect(x,4,4,50,.22) + rect(x, y,4,54-y,.9,colors[i]) +
        rect(x+10,4,2,50,.8,black) + rect(x+6,y-2,10,9,1,'#d9dce6') +
        rect(x+6,y+2,10,1,1,black) + rect(x,58,16,3,.8,colors[i])
    })
  }
  return `<svg class="front" viewBox="0 0 168 66" aria-hidden="true">${art}</svg>`
}

export function wave(kind) {
  const d = repeat(81,i => {
    const t = i/80, s = t*Math.PI*2
    const a = [
      Math.sin(2*s) * (1+0.38*Math.sin(6*s)), Math.sin(2*s + Math.sin(3*s)),
      Math.sin(s+2*Math.sin(4*s)), Math.sin(2*s)+.4*Math.sin(3*s),
      Math.sin(2*s), .58*Math.sin(2*s)+.58*Math.sin(6*s),
      Math.sin(t<.5 ? s*2 : s*4), (t*3%1-.5)*2,
      Math.sin(5*s) * (1.3-t),
      Math.sin(10*s)*Math.exp(-2.2*t)*1.5
    ][kind]
    return (i?'L':'M') + (i+2) + ' ' + (18-a*11).toFixed(2)
  })
  return `<svg class="wave" viewBox="0 0 84 36" aria-hidden="true"><path d="${d}" stroke="currentColor" fill="none" stroke-width="2.5" stroke-linejoin="round" stroke-linecap="round"/></svg>`
}
