// pieces.js: draws the chess pieces as SVG, so they stay sharp at every size.
//
// A real piece is turned on a lathe, so each one here is a stack of round parts.
// Every part gets the same left-to-right shading, which makes it look round.
// All sizes below are inside a box of 100 by 100, with the middle at x = 50.

// A flat ring: from the middle out to "half" on both sides.
const ring = (top, bottom, half) =>
  `<rect x="${50 - half}" y="${top}" width="${half * 2}" height="${bottom - top}" rx="${(bottom - top) / 2}"/>`;

// The body: narrow at the top, curving out to the wide bottom.
const body = (top, bottom, halfTop, halfBottom) => {
  const bend = top + (bottom - top) * 0.62;
  return `<path d="M${50 - halfTop} ${top}H${50 + halfTop}C${50 + halfTop} ${bend} ${50 + halfBottom} ${bend} ${50 + halfBottom} ${bottom}` +
    `H${50 - halfBottom}C${50 - halfBottom} ${bend} ${50 - halfTop} ${bend} ${50 - halfTop} ${top}Z"/>`;
};

const ball = (y, radius) => `<circle cx="50" cy="${y}" r="${radius}"/>`;

const base = (half) =>
  ring(78, 84, half - 4) +
  `<path d="M${50 - half} 94v-4q0-7 8-7h${half * 2 - 16}q8 0 8 7v4q0 1-1 1H${51 - half}q-1 0-1-1Z"/>`;

const pieceShapes = {
  p: body(48, 79, 7, 17) + base(25) + ring(43, 49, 14) + ball(32, 13),

  r: body(42, 79, 14, 20) + base(29) + ring(37, 43, 20) +
    `<path d="M28 15q0-2 2-2h7q1 0 1 1v6h7v-6q0-1 1-1h8q1 0 1 1v6h7v-6q0-1 1-1h7q2 0 2 2v19q0 4-4 4H32q-4 0-4-4Z"/>`,

  b: body(50, 79, 7, 18) + base(27) + ring(45, 51, 15) + ring(40, 46, 10) +
    `<path d="M41 41C33 33 38 21 50 11C62 21 67 33 59 41Z"/>` + ball(9, 4) +
    `<path class="cut" d="M53 30L60 20"/>`,

  q: body(47, 79, 8, 20) + base(30) + ring(42, 48, 16) + ring(37, 43, 11) +
    `<path d="M40 38C38 31 33 24 29 17Q34 21 38 14Q43 21 50 12Q57 21 62 14Q66 21 71 17C67 24 62 31 60 38Z"/>` + ball(9, 4.5),

  k: body(47, 79, 9, 21) + base(31) + ring(42, 48, 17) + ring(37, 43, 12) +
    `<path d="M39 38C37 31 34 26 32 21Q41 14 50 14Q59 14 68 21C66 26 63 31 61 38Z"/>` +
    `<path d="M47.5 15V11H43V6.5H47.5V2H52.5V6.5H57V11H52.5V15Z"/>`,

  n: base(28) +
    `<path d="M31 79C31 66 45 60 46 48C41 52 37 51 34 54C31 59 26 62 22 58C17 55 17 49 21 44C26 37 28 31 34 25L35 12L44 19C64 20 76 38 74 60C73 68 70 73 70 79Z"/>` +
    `<path class="cut" d="M52 25C64 31 68 45 65 62M46 48C50 45 52 41 51 36M22 54L28 51"/>` +
    `<circle class="eye" cx="36" cy="33" r="2.4"/>`,
};

// Light from the left. White pieces are boxwood, black pieces are ebony.
const shading = (id, stops) =>
  `<linearGradient id="${id}">${stops.map(([at, color]) => `<stop offset="${at}" stop-color="${color}"/>`).join("")}</linearGradient>`;

document.body.insertAdjacentHTML("afterbegin",
  `<svg width="0" height="0" style="position:absolute" aria-hidden="true"><defs>` +
  shading("boxwood", [[0, "#c79f69"], [0.28, "#fffaf0"], [0.55, "#f1dcb4"], [1, "#a9793f"]]) +
  shading("ebony", [[0, "#171114"], [0.26, "#7d6c6e"], [0.5, "#362b2f"], [1, "#0b0809"]]) +
  `</defs></svg>`);

// Makes one piece. The letter is the same as in the C++ code: PNBRQK is white, pnbrqk is black.
function pieceNode(letter) {
  const holder = document.createElement("div");
  const kind = letter.toLowerCase();
  holder.className = "piece " + (letter === kind ? "black" : "white");
  holder.innerHTML = `<svg viewBox="0 0 100 100" aria-hidden="true">` +
    `<ellipse class="shadow" cx="53" cy="93" rx="33" ry="5"/>${pieceShapes[kind]}</svg>`;
  return holder;
}
