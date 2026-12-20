const sets = [
  ["First Light", "Sweep + two sends", "#c9fa79", "BAND"],
  ["Glass Tide", "Six-voice chords", "#a9d8fa", "DSP"],
  ["Night Train", "16-bar journey", "#ffc19c", "SEQ"],
  ["Night Ferry", "Routes in motion", "#c8c0fb", "PATCH"],
  ["Tide", "Lua writes the tune", "#9ee2ce", "LUA"],
  ["Afterglow", "All four engines", "#ffadc4", "STUDIO"],
];
const art = (index) => {
  const strokes = [];
  function line(d, width = 1.6) {
    strokes.push('<path d="' + d + '" stroke-width="' + width + '"/>');
  }
  for (let n = 0; n < 12; n++) {
    const t = n / 11;
    if (index === 0)
      line(
        "M0 " + (71 - t * 28) + " Q44 " + (80 - t * 36) + " 85 " + (55 - t * 48) + " T180 " + (52 - t * 14),
      );
    if (index === 1)
      strokes.push(
        '<ellipse cx="' +
          (38 + n * 9.5) +
          '" cy="40" rx="28" ry="33" transform="rotate(' +
          (n * 10 - 56) +
          " " +
          (38 + n * 9.5) +
          ' 40)"/>',
      );
    if (index === 2) line("M" + (-80 + n * 23) + " 86 L" + (58 + n * 6) + " 28 L" + (58 + n * 6) + " 3");
    if (index === 3)
      line(
        "M0 " +
          (16 + n * 4.2) +
          " H" +
          (20 + n * 4.1) +
          " Q" +
          (37 + n * 3.4) +
          " " +
          (16 + n * 4.2) +
          " " +
          (57 + n * 4) +
          " 40 T" +
          (105 + n * 3.8) +
          " " +
          (67 - n * 5) +
          " H180",
      );
    if (index === 5)
      strokes.push(
        '<ellipse cx="90" cy="40" rx="' +
          (79 - 4 * n) +
          '" ry="' +
          (35 - 2.5 * n) +
          '" transform="rotate(' +
          (n * 7 - 42) +
          ' 90 40)"/>',
      );
    if (index === 4)
      line(
        "M0 " +
          (10 + n * 4.5) +
          " Q25 " +
          (64 - t * 50) +
          " 49 " +
          (47 + t * 22) +
          " T92 " +
          (41 - t * 24) +
          " T138 " +
          (35 + t * 32) +
          " T182 " +
          (28 + t * 8),
      );
  }
  if (index === 0) strokes.push('<circle cx="132" cy="24" r="13" fill="currentColor"/>');
  if (index === 2) strokes.push('<circle cx="28" cy="16" r="11" fill="currentColor"/>');
  return (
    '<svg viewBox="0 0 180 80" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.6">' +
    strokes.join("") +
    "</svg>"
  );
};
