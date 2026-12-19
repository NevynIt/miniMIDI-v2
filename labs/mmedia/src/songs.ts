// Format 0, 96 ticks per quarter. Each step lasts an eighth note.
export const demos = (
  [
    [
      "Copper steps",
      4,
      [60, 64, 67, 71, 74, 71, 67, 64, 57, 60, 64, 67, 71, 67, 64, 60],
    ],
    [
      "Night bus",
      81,
      [48, 60, 55, 58, 51, 63, 58, 55, 53, 60, 65, 68, 55, 62, 67, 65],
    ],
    [
      "Window light",
      0,
      [72, 69, 65, 60, 64, 67, 71, 76, 74, 71, 67, 62, 64, 67, 72, 79],
    ],
  ] as [string, number, number[]][]
).map(([name, program, notes]: [string, number, number[]]) => ({
  name,
  fileName: name + ".mid",
  credits: "mMedia · original study",
  read() {
    const events = [0, 192, program];
    for (let bar = 0; bar < 8; bar++)
      for (const [i, n] of notes.entries()) {
        const pitch = n + (bar % 2 ? 5 : 0);
        events.push(
          0,
          144,
          pitch,
          i % 4 ? 72 : 102,
          42,
          128,
          pitch,
          0,
          6,
          153,
          i % 4 === 0 ? 36 : i % 4 === 2 ? 38 : 42,
          50,
        );
        events.push(0, 137, i % 4 === 0 ? 36 : i % 4 === 2 ? 38 : 42, 0);
      }
    events.push(0, 255, 47, 0);
    return new Uint8Array([
      77,
      84,
      104,
      100,
      0,
      0,
      0,
      6,
      0,
      0,
      0,
      1,
      0,
      96,
      77,
      84,
      114,
      107,
      0,
      0,
      events.length >> 8,
      events.length & 255,
      ...events,
    ]).buffer;
  },
}));
