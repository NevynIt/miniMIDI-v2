export const tones = ['Glass', 'Twin pluck', 'FM bell', 'Reed']
export const fxTypes = [
  ['Transpose', -24, 24, 1, 12, ' st'],
  ['Harmony', -12, 12, 1, 2, ' st'],
  ['Velocity', 0.1, 2, 0.05, 0.8, '×'],
  ['Channel', 1, 16, 1, 2, ''],
  ['Block notes'],
  ['Gain', 0, 2, 0.01, 0.5, '×'],
  ['Reverb', 0, 1, 0.01, 0.5, '%'],
  ['Echo', 0, 1, 0.01, 0.36, '%'],
  ['Low pass', 0, 1, 0.01, 0.4, '%'],
  ['Drive', 1, 8, 0.1, 2, '×'],
  ['Invert'],
]
export const names = [
  'Midnight Glass',
  'Room & echo',
  'Studio Kit',
  'Stereo check',
  'Seven events',
  'Feedback',
  'Blank',
]
export function scene(i = 0) {
  const synths = [
    [14, 24],
    [14, 25],
    [15, 24],
    [15, 25],
  ]
  const fx = (t, v) => [{ slot: 0, t, v }]
  const rig = {
    scene: i,
    bpm: 104,
    tick: 48,
    tones: [0, 1],
    snare: 0,
    stereo: true,
    slots: [16, 17],
    absent: [],
    steps: [60, -1, 67, 72, 64, 67, -1, 74, 57, -1, 64, 69, 55, 62, 67, -1],
    fx: { 0: fx(1, 2), 14: fx(6, 0.5), 26: fx(7, 0.42) },
    routes: [
      [0, 8],
      [0, 11, 1],
      [1, 9],
      [2, 8],
      [4, 8],
      ...synths,
      [14, 26],
      [14, 27],
      [15, 26],
      [15, 27],
    ],
  }
  switch (i) {
    case 1:
      rig.routes = [
        [0, 9],
        [0, 11],
        [1, 9],
        [2, 9],
        [4, 9],
        [15, 24],
        [15, 25],
        [15, 26],
        [20, 26],
      ]
      rig.fx = { 0: fx(1, 2), 15: fx(6, 0.7), 26: fx(7, 0.65) }
      break
    case 2:
      rig.steps = [36, -1, -1, 36, 38, -1, 36, -1, 36, -1, 36, -1, 38, -1, 38, -1]
      rig.routes = [
        [1, 10],
        [0, 10],
        [16, 24],
        [17, 25],
        [18, 26],
        [19, 27],
      ]
      rig.fx = {}
      rig.snare = 40
      break
    case 3:
      rig.routes = [
        [31, 24],
        [32, 25],
        [31, 26],
        [32, 27],
      ]
      rig.fx = {}
      break
    case 4:
      rig.routes = [0, 1, 2, 3]
        .flatMap((a) => [
          [a, 8],
          [a, 11],
        ])
        .concat([[4, 8], ...synths])
      rig.fx = {}
      break
    case 5:
      rig.routes = [
        [0, 8],
        [1, 8],
        [14, 24],
        [14, 25],
        [14, 28],
        [5, 8],
      ]
      rig.fx = {}
      break
    case 6:
      rig.fx = {}
      rig.routes = []
  }
  return rig
}
export function validate(data, types) {
  const int = (v, lo, hi) => Number.isInteger(v) && v >= lo && v <= hi
  const error = () => {
    throw new Error('Invalid patch file')
  }
  if (
    !data ||
    !int(data.scene, 0, names.length - 1) ||
    !int(data.bpm, 50, 195) ||
    ![48, 64].includes(data.tick) ||
    !int(data.snare, 0, 100) ||
    typeof data.stereo !== 'boolean'
  )
    error()
  for (const [v, n, test] of [
    [data.tones, 2, (i) => int(i, 0, 3)],
    [data.steps, 16, (i) => int(i, -1, 127)],
    [data.slots, 2, (i) => types[i] === 2 && Number.isInteger(i)],
  ]) {
    if (!Array.isArray(v) || v.length !== n || !v.every(test)) error()
  }
  if (!Array.isArray(data.absent) || !data.absent.every((p) => [3, 12, 13, 20].includes(p))) error()
  if (!Array.isArray(data.routes) || data.routes.length > 96) error()
  const seen = new Set()
  for (const route of data.routes) {
    if (!Array.isArray(route) || ![2, 3].includes(route.length)) error()
    const [a, b, d = 0] = route
    if (
      !int(a, 0, types.length - 1) ||
      !int(b, 0, types.length - 1) ||
      types[a] % 2 ||
      types[b] !== types[a] + 1 ||
      ![0, 1].includes(d) ||
      seen.has(a + '-' + b)
    )
      error()
    seen.add(a + '-' + b)
  }
  if (!data.fx || Array.isArray(data.fx) || typeof data.fx !== 'object') error()
  for (const [p, chain] of Object.entries(data.fx)) {
    if (String(+p) !== p || !int(+p, 0, types.length - 1) || !Array.isArray(chain) || chain.length > 4)
      error()
    const slots = new Set()
    for (const { slot, t, v, off } of chain) {
      if (
        !int(slot, 0, 3) ||
        slots.has(slot) ||
        !int(t, 0, fxTypes.length - 1) ||
        t < 5 !== types[p] < 2 ||
        !Number.isFinite(v) ||
        v < (fxTypes[t][1] ?? 0) ||
        v > (fxTypes[t][2] ?? 0) ||
        ![undefined, true, false].includes(off)
      )
        error()
      slots.add(slot)
    }
  }
  return data
}
