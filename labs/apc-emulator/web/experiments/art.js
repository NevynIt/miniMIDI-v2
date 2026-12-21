const ink = "#101c3d",
  cream = "#ffdfab",
  red = "#ff593b",
  gold = "#ffb525",
  sea = "#32b6af",
  sky = "#81ccde";
const paint = [red, sea, gold, cream, sky],
  night = [ink, "#162b41", "#13353a", "#311e3c", "#14234b", "#013943"];
export function artprint(rec) {
  let id = rec.id,
    pitch = id.startsWith("I"),
    n = Number(id.slice(1)),
    c = paint[(n + 1) % 3],
    h = paint[(n + 2) % 3],
    v = paint[n % 3],
    w = cream,
    d = ink,
    bg = night[n % night.length];
  let circle = (x, y, r, f, s = "none", sw = 1) =>
      '<circle cx="' +
      x +
      '" cy="' +
      y +
      '" r="' +
      r +
      '" fill="' +
      f +
      '" stroke="' +
      s +
      '" stroke-width="' +
      sw +
      '"/>',
    rect = (x, y, a, b, f, r = 0) =>
      '<rect x="' +
      x +
      '" y="' +
      y +
      '" width="' +
      a +
      '" height="' +
      b +
      '" rx="' +
      r +
      '" fill="' +
      f +
      '"/>',
    path = (l, f = "none", s = "none", sw = 1) =>
      '<path d="' + l + '" fill="' + f + '" stroke="' + s + '" stroke-width="' + sw + '"/>',
    line = (l, s = w, sw = 3) => path(l, "none", s, sw),
    g = (x, y, scale, rot, z) =>
      '<g transform="translate(' + x + " " + y + ") rotate(" + rot + ") scale(" + scale + ')">' + z + "</g>",
    many = (count, fn) => Array.from({ length: count }, (_, j) => fn(j)).join(""),
    keys =
      rect(-59, -26, 118, 55, d, 3) +
      many(10, (j) => rect(-54.5 + 11 * j, -21, 9.7, 43, [2, 5, 7].includes(j) ? w : w, 1)) +
      [0, 1, 3, 4, 5, 7, 8].map((j) => rect(-48 + 11 * j, -22, 7, 27, d, 1)).join(""),
    pads =
      rect(-62, -40, 124, 80, sea, 5) +
      many(40, (j) =>
        rect(
          -55 + (j % 8) * 14,
          -33 + Math.floor(j / 8) * 13.7,
          11.9,
          11.7,
          [0, 5, 10, 14, 21, 24, 30, 31, 34, 37].includes(j) ? gold : j % 3 === 0 ? red : d,
          1.6,
        ),
      ),
    piano =
      rect(-65, -50, 130, 100, sea, 6) +
      g(-16, -19, 0.61, 0, pads) +
      many(
        6,
        (j) =>
          circle(33 + (j % 3) * 11, -29 + Math.floor(j / 3) * 18, 4.6, d) +
          circle(32 + (j % 3) * 11, -31 + Math.floor(j / 3) * 18, 3.8, w),
      ) +
      g(0, 22, 1, 0, keys),
    note = (color) =>
      line("M9 10V-36", color, 5) +
      path("M7-38Q40-35 33-7Q29-22 8-20Z", color) +
      g(0, 10, 1, -17, '<ellipse rx="15" ry="10" fill="' + color + '"/>'),
    chip =
      rect(-38, -40, 76, 80, sea, 5) +
      many(9, (j) => rect(-43, -32 + j * 7.5, 10, 4, gold, 1) + rect(33, -32 + j * 7.5, 10, 4, gold, 1)) +
      line("M-34-21H-23L-11-8M-34 28H-5V8M32 20H24L10 6M12-6H25V-22H31", w, 1.8) +
      g(0, -2, 1, -45, rect(-15, -15, 30, 30, d, 2) + circle(-8, 8, 2, w)) +
      rect(-12, -44, 24, 12, w, 1) +
      rect(6, 23, 18, 8, d, 1) +
      circle(-24, 17, 5, red),
    face =
      circle(0, 0, 43, c) +
      circle(0, 0, 36, w) +
      many(12, (j) => g(0, 0, 1, j * 30, rect(-1.3, -32, 2.6, 6, d))),
    wave = (color) =>
      many(24, (j) => {
        let b = Math.round((9 + 19 * Math.sin(j / 9) ** 2) * (1 + Math.sin(j * 1.83) * 0.66));
        return rect((j - 12) * 4.5, -b, 3.1, 2 * b, color, 1);
      }),
    card =
      path("M-31-47H12L32-26V47H-31V-7H-25V-15H-31Z", red) +
      many(6, (j) => rect(-26 + 7.7 * j, -40, 5, j % 2 ? 17 : 14, gold)) +
      path("M-31 9H32V42H-31Z", w) +
      g(0, 26, 0.42, 0, wave(d)),
    speaker =
      circle(0, 0, 50, sea) +
      circle(0, 0, 43, d) +
      circle(0, 0, 38, "none", sea, 2) +
      circle(0, 0, 31, "none", c, 4) +
      circle(0, 0, 20, "none", c, 1.8) +
      circle(0, 0, 14, w) +
      path("M-6 10Q11 3 6-10Q21 12-6 10", gold),
    window1 =
      rect(-55, -39, 110, 78, w, 4) +
      rect(-49, -26, 98, 59, d, 2) +
      many(3, (j) => circle(-45 + j * 8, -32, 2.5, [red, sea, gold][j])) +
      g(0, 3, 0.75, 0, wave(sea)),
    echo = many(4, (j) =>
      line(
        "M" +
          (-41 + j * 21) +
          " " +
          (-16 - j * 9) +
          "q" +
          (16 + j * 11) +
          " " +
          (16 + j * 9) +
          " 0 " +
          (32 + j * 18),
        [gold, w, sea, red][j],
        10 - j * 1.5,
      ),
    ),
    lanes = many(3, (j) => {
      let a = j * 24 - 24;
      return (
        line("M-76 " + a + " H-33 L-12 " + (a - 15) + " H18 L35 " + a + "H76", [sea, w, gold][j], 5) +
        circle(-75, a, 5, [sea, w, gold][j]) +
        circle(74, a, 5, [sea, w, gold][j])
      );
    }),
    score =
      path("M-47-51L49-47L45 51L-46 48Z", w) +
      many(6, (j) => rect(-39, -28 + j * 11, 77, 1.4, d)) +
      g(-19, 7, 0.54, 0, note(d)) +
      g(4, -4, 0.56, 0, note(red)) +
      g(23, 16, 0.5, 0, note(d)),
    orb = circle(0, 0, 41, gold) + path("M-42-9Q13 11 31-37Q56-18 17 7Q-12 22-42-9Z", bg),
    lamp = many(9, (j) => g(0, 0, 1, j * 40, path("M-5-13L-8-44L4-41L1-16Z", j % 3 ? w : gold))),
    art = {
      note: note(gold),
      key: rect(-65, -34, 130, 68, sea, 4) + keys,
      chip,
      apc: piano,
      clock: face + line("M0-24V0L20 11", d, 5) + circle(0, 0, 5, red),
      pads,
      card,
      speaker,
      burst: lamp,
      orb,
      moon: orb,
      window: window1,
      score,
      lanes,
      echo,
      wave: wave(gold),
      reply: many(4, (j) => g(-53 + j * 34, [8, -19, -4, 8][j], 0.72, 0, note(j == 1 ? gold : w))),
      notes: g(-35, 13, 0.82, -8, note(w)) + g(10, -11, 0.92, 6, note(gold)) + g(46, 8, 0.6, 12, note(red)),
      snare:
        path("M-43-13V22C-41 47 43 47 43 22V-13Z", red) +
        line("M-41-16L-25 31L-8 0L7 36L24-1L40 24", w, 3) +
        '<ellipse cy="-13" rx="43" ry="16" stroke="' +
        gold +
        '" stroke-width="5" fill="' +
        w +
        '"/>' +
        line("M-48-63L3-14M25-17L64-61", gold, 5) +
        circle(3, -14, 5, d) +
        circle(25, -17, 5, d),
      reed:
        path("M-5-54L5-54L12 12L30 44H-30L-11 13Z", sea) +
        rect(-9, -54, 18, 10, gold) +
        rect(-12, -39, 24, 6, gold) +
        many(5, (j) => circle(-4 + 8 * (j % 2), j * 11 - 27, 3.6, w)) +
        rect(-33, 41, 66, 8, gold, 2),
      bars: many(
        8,
        (j) =>
          rect(-76 + j * 19, -26, 15, 51, j == 4 || j == 5 ? bg : j > 5 ? gold : sea, 1) +
          rect(-76 + j * 19, -31, 15, 2, w, 0) +
          rect(-76 + j * 19, 28, 15, 2, w, 0),
      ),
      page: score,
      lens:
        line("M16 19L50 57", red, 14) +
        circle(-4, -6, 32, "none", gold, 7) +
        line("M-27-4Q-24-26-4-27", w, 3),
      scope:
        rect(-55, -42, 110, 84, sea, 6) +
        rect(-49, -36, 98, 61, d, 4) +
        line("M-48 5H-29L-20-19L-5 15L6-23L15 4H46", gold, 4) +
        many(3, (j) => circle(13 + j * 13, 33, 4, w)),
      plug:
        line("M-48 55Q0 68 0 15", gold, 10) +
        rect(-18, -50, 36, 39, w, 2) +
        rect(-11, -43, 7, 10, d) +
        rect(5, -43, 7, 10, d) +
        rect(-24, -21, 48, 50, red, 4) +
        rect(-12, 23, 24, 14, red, 1) +
        line("M-14-6H14M-14 3H14M-14 12H14", d, 3),
      question: line("M-25-19C-28-63 46-58 24-17Q19-9 0 0V14", gold, 13) + circle(0, 36, 8, w),
      headphone:
        line("M-46 4C-46-67 46-67 46 4", sea, 11) +
        rect(-50, -6, 23, 43, gold, 7) +
        rect(27, -6, 23, 43, gold, 7) +
        rect(-32, -12, 9, 55, red, 3) +
        rect(23, -12, 9, 55, red, 3),
      screen:
        rect(-52, -36, 104, 72, sea, 4) +
        rect(-46, -31, 92, 62, d, 2) +
        many(4, (j) => rect(-37 + j * 20, 18 - 6 * (j + 1), 14, 6 * (j + 1), j == 3 ? gold : w)) +
        rect(-37, -22, 30, 4, w) +
        rect(-37, -13, 20, 3, w) +
        circle(29, -17, 4, red),
      stop: circle(0, 0, 46, red) + rect(-19, -19, 38, 38, w, 2),
      quiet: line("M-43 0H43", w, 3) + circle(44, 0, 4, w),
      loop: line("M34-22A41 41 0 1 0 40 12", sea, 9) + path("M12-17L43-38L45-5Z", gold),
      disc:
        circle(0, 0, 49, w) +
        circle(0, 0, 43, d) +
        many(4, (j) => circle(0, 0, 24 + j * 5, "none", sea, 1)) +
        circle(0, 0, 18, red) +
        circle(0, 0, 4, w),
      halo: many(3, (j) => circle(0, 0, 32 + j * 10, "none", [w, gold, red][j], j + 2)),
      laptop: window1 + path("M-55 39H55L70 50H-70Z", sea) + rect(-70, 50, 140, 4, w),
      lid:
        path("M-60-30L65 14H-55L-66 7H40L-62-23Z", sea) +
        rect(-66, 11, 132, 7, w) +
        circle(-23, -13, 3, gold),
      four:
        line("M-72-26L65 27V-29L-68 30Z", gold, 3) +
        many(4, (j) => g(j % 2 ? 66 : -66, j < 2 ? -26 : 28, 0.58, j % 2 ? 13 : -12, chip)) +
        circle(0, 0, 25, d),
      tick: circle(0, 0, 35, sea) + line("M-20 1L-5 16L20-17", w, 8),
      cross: line("M-53-24C0-24 0 24 53 24", red, 7) + line("M-53 24C0 24 0-24 53-24", gold, 7),
      gap:
        many(5, (j) => circle(-44 + j * 22, 0, 8, j == 2 ? bg : gold, j == 2 ? w : gold, 2)) +
        g(-5, -19, 0.47, 1, note(cream)),
      knob:
        many(13, (j) => g(0, 0, 1, j * 23 - 136, rect(-1.5, -46, 3, 11, w))) +
        circle(0, 0, 31, sea) +
        circle(-2, -3, 25, d) +
        line("M0 0L15-20", gold, 6) +
        circle(0, 0, 4, red),
      case:
        line("M-18-32V-51H18V-32", w, 6) +
        rect(-58, -36, 116, 72, sea, 7) +
        rect(-40, -36, 8, 72, gold) +
        rect(32, -36, 8, 72, gold) +
        rect(-60, -12, 120, 5, d) +
        rect(-10, -16, 20, 12, w, 2),
    };
  function pieces(script) {
    return script
      .split(";")
      .map((part) => {
        let [nm, x, y, z, r] = part.split(" ");
        if (!art[nm]) throw Error(nm);
        return g(x, y, z, r || 0, art[nm]);
      })
      .join("");
  }
  let back =
    rect(0, 0, 320, 180, bg) +
    circle(n % 2 ? 295 : 23, n % 4 ? 190 : 0, 66, v) +
    circle(n % 2 ? 295 : 23, n % 4 ? 190 : 0, 49, bg);
  const ribbons = [
    "M-8 150 C80 -25 239 219 339 33",
    "M-12 51 Q60 174 158 81 T330 100",
    "M-9 113 C60 50 121 227 231 75 Q288 4 337 71",
    "M-12 179 Q113 -4 334 98",
    "M-12 42 Q128 90 151 126 T342 36",
    "M-24 120 Q124 190 190 87 T332 35",
  ];
  back += many(4, (j) => g(0, j * 6 - 10, 1, 0, line(ribbons[n % 6], j === 3 ? c : h, j === 3 ? 5 : 1.2)));
  const scene = pieces(rec.scene);
  return (
    '<svg class="print" viewBox="0 0 320 180" aria-hidden="true" focusable="false">' +
    back +
    scene +
    '<rect width="320" height="180" fill="url(#inkgrain)" opacity=".14"/></svg>'
  );
}
