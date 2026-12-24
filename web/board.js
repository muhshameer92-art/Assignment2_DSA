// board.js: draws a chessboard and moves the pieces on it.
//
// It knows no rules of chess. The C++ server says which squares each move
// touches and what the whole board looks like afterwards, and this file shows it.
// Squares are numbered like in ChessBoard.h: 0 is a8, 7 is h8, 63 is h1.

const calmMotion = matchMedia("(prefers-reduced-motion: reduce)"); // the visitor asked for less movement

const placeOf = (square) => `translate(${(square % 8) * 100}%, ${Math.floor(square / 8) * 100}%)`;

function createBoard() {
  const squares = [];
  const surface = el("div", { class: "squares" });
  for (let i = 0; i < 64; i++) {
    const light = (Math.floor(i / 8) + i) % 2 === 0;
    // Each square shows another part of the wood picture, so no two look the same.
    const grain = `background-position:${(i * 37) % 100}% ${(i * 61) % 100}%`;
    squares.push(el("div", { class: "sq " + (light ? "light" : "dark"), style: grain }));
  }
  const pieceLayer = el("div", { class: "pieces" });
  const callout = el("div", { class: "callout" });
  surface.append(...squares, pieceLayer, callout);

  const node = el("div", { class: "chessboard", role: "img", "aria-label": "Chessboard" },
    el("div", { class: "files", "aria-hidden": "true" }, [..."abcdefgh"].map((letter) => el("span", {}, letter))),
    el("div", { class: "ranks", "aria-hidden": "true" }, [..."87654321"].map((digit) => el("span", {}, digit))),
    surface);

  let pieces = new Map(); // square number -> the piece standing there
  let shown = "";
  let calloutTimer;

  function put(letter, square) {
    const piece = pieceNode(letter);
    piece.dataset.letter = letter;
    piece.style.transform = placeOf(square);
    pieceLayer.append(piece);
    pieces.set(square, piece);
    return piece;
  }

  // Puts every piece exactly where the server says it is.
  function show(position) {
    pieceLayer.replaceChildren();
    pieces = new Map();
    [...position].forEach((letter, square) => {
      if (letter !== ".") put(letter, square);
    });
    shown = position;
  }

  // Colours the squares of the last move and the king in check.
  function mark(move, mate = false) {
    squares.forEach((square, i) => {
      square.classList.remove("selected");
      square.classList.toggle("last", Boolean(move) && (i === move.from || i === move.to));
      square.classList.toggle("check", Boolean(move) && i === move.check);
      square.classList.toggle("mate", mate && i === move.check);
    });
    if (mate) pieces.get(move.check).classList.add("fallen");
  }

  function say(text) {
    clearTimeout(calloutTimer);
    callout.textContent = text;
    callout.classList.add("show");
    calloutTimer = setTimeout(() => callout.classList.remove("show"), 900);
  }

  // Slides a piece. A knight goes along its L: two squares one way, then one to the side.
  function slide(piece, from, to, time) {
    const steps = [{ transform: placeOf(from) }, { transform: placeOf(to) }];
    if (piece.dataset.letter.toLowerCase() === "n") {
      const down = Math.floor(to / 8) - Math.floor(from / 8);
      const corner = Math.abs(down) === 2 ? from + down * 8 : from + (to % 8) - (from % 8);
      steps.splice(1, 0, { transform: placeOf(corner), offset: 0.62 });
    }
    piece.classList.add("moving");
    piece.style.transform = placeOf(to);
    const animation = piece.animate(steps, { duration: calmMotion.matches ? 0 : time, easing: "cubic-bezier(.4, 0, .2, 1)" });
    // "finished" fails when show() removes the piece half way, which is fine
    return animation.finished.catch(() => {}).then(() => piece.classList.remove("moving"));
  }

  // Shows one move: light up the piece, slide it, then show what it did.
  // "stopped" tells whether the viewer jumped to another move in the meantime.
  async function play(move, before, time, stopped) {
    if (shown !== before) show(before);
    mark(null);
    squares[move.from].classList.add("selected");
    await wait(time * 0.22);
    if (stopped()) return;

    const piece = pieces.get(move.from);
    const taken = move.captured === undefined ? null : pieces.get(move.captured);
    const slides = [slide(piece, move.from, move.to, time * 0.5)];
    if (move.rook) slides.push(slide(pieces.get(move.rook.from), move.rook.from, move.rook.to, time * 0.5));
    await Promise.all(slides);
    if (stopped()) return;

    if (taken) {
      const burst = el("i", { class: "burst", style: `transform:${placeOf(move.captured)}` });
      surface.append(burst);
      setTimeout(() => burst.remove(), 500);
    }
    show(move.squares); // from the server, so the board can never drift from the real game
    mark(move, move.san.endsWith("#"));
    if (move.san.endsWith("#")) say("Checkmate");
    else if (move.san.endsWith("+")) say("Check");
    else if (move.rook) say("Castles");
    else if (move.san.includes("=")) say("Promotion");
  }

  return { node, show, mark, play };
}

const wait = (time) => new Promise((done) => setTimeout(done, time));
