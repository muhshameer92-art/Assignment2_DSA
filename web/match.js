// match.js: the match screen, in three stages.
//
//   setup   choose the players and the time control
//   play    the panels glide apart and the game is shown on the board
//   result  who won, and why
//
// The C++ server plays the whole game and sends every move with its clock times.
// This file only shows them. It never decides a move, a clock or a result.

const avatar = (username) =>
  el("span", { class: "avatar", "aria-hidden": "true" }, username ? [...username][0] : "?");

// 65000 becomes "1:05". The last 20 seconds also show tenths: "0:07.4".
function clockText(ms) {
  const tenths = Math.ceil(ms / 100);
  const seconds = ms < 20000 ? Math.floor(tenths / 10) : Math.ceil(ms / 1000);
  const text = `${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, "0")}`;
  return ms < 20000 ? `${text}.${tenths % 10}` : text;
}

// Changes the layout, then lets each node glide from its old place to the new one.
function glide(nodes, change, time = 1100) {
  const before = nodes.map((node) => node.getBoundingClientRect());
  change();
  if (calmMotion.matches) return;
  nodes.forEach((node, i) => {
    const after = node.getBoundingClientRect();
    if (!before[i].width || !after.width) return; // it was hidden, so there is no old place
    const x = before[i].left + before[i].width / 2 - after.left - after.width / 2;
    const y = before[i].top + before[i].height / 2 - after.top - after.height / 2;
    node.animate(
      [{ transform: `translate(${x}px, ${y}px) scale(${before[i].width / after.width})` }, { transform: "none" }],
      { duration: time, easing: "cubic-bezier(.22, .8, .24, 1)" });
  });
}

/* ---------- Setup: time controls ---------- */

function timePicker(options) {
  const choice = (value, text, checked) =>
    el("label", { class: "choice" },
      el("input", { type: "radio", name: "time", value, checked }), el("span", {}, text));

  const groups = new Map(); // "Blitz" -> its time controls, in the order the server sent them
  for (const preset of options.presets) {
    if (!groups.has(preset.category)) groups.set(preset.category, []);
    groups.get(preset.category).push(preset);
  }

  const minutes = el("input", { id: "custom-minutes", type: "number", min: 1, max: options.maxMinutes, value: 7, inputmode: "numeric" });
  const increment = el("input", { id: "custom-increment", type: "number", min: 0, max: options.maxIncrement, value: 3, inputmode: "numeric" });
  const custom = el("div", { class: "row custom-time", hidden: true },
    el("div", {}, el("label", { for: "custom-minutes" }, "Minutes each"), minutes),
    el("div", {}, el("label", { for: "custom-increment" }, "Extra seconds per move"), increment));

  const node = el("fieldset", { class: "times", onchange: () => { custom.hidden = picked() !== "custom"; } },
    el("legend", {}, "Time control"),
    el("div", { class: "time-groups" },
      [...groups].map(([category, presets]) =>
        el("div", { class: "time-group" }, el("h2", {}, category),
          el("div", { class: "choices" }, presets.map((p) => choice(p.name, p.name, p.name === "5+0"))))),
      el("div", { class: "time-group" }, el("h2", {}, "Your own"),
        el("div", { class: "choices" }, choice("custom", "Custom", false)))),
    custom);

  const picked = () => node.querySelector("input[name=time]:checked").value;

  function read() {
    if (picked() !== "custom") {
      const { minutes, increment } = options.presets.find((p) => p.name === picked());
      return { minutes, increment };
    }
    const own = { minutes: Number(minutes.value), increment: Number(increment.value) };
    if (minutes.value === "" || increment.value === "" || !Number.isInteger(own.minutes) || !Number.isInteger(own.increment)) {
      throw new Error("Enter whole numbers for the minutes and the extra seconds.");
    }
    return own; // the server checks the limits
  }
  return { node, read };
}

/* ---------- A player's panel ---------- */

function playerPanel(id, label, color, players, selected) {
  const select = playerSelect(id, players, selected);
  const picture = el("div", { class: "portrait" });
  const name = el("strong", { class: "panel-name" });
  const facts = el("p", { class: "panel-facts" });
  const clock = el("div", { class: "clock", role: "timer" });
  const node = el("section", { class: "player-panel " + color, "aria-label": label },
    picture,
    el("div", { class: "panel-text" },
      el("label", { class: "side-label", for: id }, label),
      el("div", { class: "pick" }, select),
      name,
      facts),
    clock);

  function show(player) {
    const badge = pieceNode(color === "white" ? "K" : "k");
    picture.replaceChildren(avatar(player && player.username), badge);
    name.textContent = player ? player.username : "";
    facts.textContent = player ? `Score ${number(player.score)}, level ${player.level}` : "Choose a player to see their score.";
  }
  const showSelected = () => show(players.find((p) => p.username === select.value));
  select.addEventListener("change", showSelected);
  showSelected();

  return { node, select, clock, show };
}

/* ---------- The screen ---------- */

async function matchScreen(username) {
  const [players, times] = await Promise.all([api.getPlayers(), api.getTimeControls()]);
  if (players.length < 2) return [heading("Play a match"), needPlayers("A match needs two registered players.")];

  const sides = [
    playerPanel("player-1", "White", "white", players, cleanName(username)),
    playerPanel("player-2", "Black", "black", players, ""),
  ];
  const picker = timePicker(times);
  const error = errorLine();
  const startButton = el("button", { class: "big" }, "Start match");
  const board = createBoard();

  const strip = el("div", { class: "strip" });
  const history = el("tbody");
  const historyBox = el("div", { class: "history", tabindex: 0, role: "region", "aria-label": "Moves so far" },
    el("table", {},
      el("thead", {}, el("tr", {}, el("th", { scope: "col" }, "White"), el("th", { scope: "col" }, "Black"))),
      history));
  const controls = el("div", { class: "controls" });
  const summary = el("section", { class: "summary-card", "aria-live": "polite" });

  const setup = el("form", {
    class: "setup",
    novalidate: true,
    onsubmit: (event) => {
      event.preventDefault();
      runAction(startButton, error, start);
    },
  }, picker.node, error, startButton);

  const arena = el("div", { class: "arena", "data-stage": "setup" },
    sides[0].node,
    el("div", { class: "centre" }, setup, strip, board.node),
    sides[1].node,
    el("section", { class: "moves", "aria-label": "Move history" }, controls, historyBox),
    summary);

  const setStage = (stage, moving) => glide(moving, () => {
    arena.dataset.stage = stage;
    title.hidden = stage !== "setup";
    window.scrollTo(0, 0);
  });

  async function start() {
    const names = sides.map((side) => side.select.value);
    if (!names[0] || !names[1]) throw new Error("Choose both players first.");
    const control = picker.read();
    startButton.textContent = "Setting up the board…";
    try {
      const match = await api.playMatch(names[0], names[1], control);
      if (arena.isConnected) openArena(match);
    } finally {
      startButton.textContent = "Start match";
    }
  }

  // The match is over on the server by now. From here on we only show it.
  function openArena(match) {
    const { game } = match;
    const moves = game.moves;
    let index = 0; // moves on the board now
    let reached = 0; // moves revealed so far, so that nothing gives the ending away
    let playing = true;
    let ended = false; // the result has been shown
    let speed = 1;
    let run = 0; // changes whenever the viewer jumps, which stops the move being shown

    // Long games get less time per move. Around 45 seconds for a usual one.
    const pace = Math.min(800, Math.max(360, 42000 / moves.length));
    const squaresAt = (i) => (i === 0 ? game.start : moves[i - 1].squares);
    const startTime = game.timeControl.minutes * 60000;
    const clocksAt = (i) => (i === 0 ? [startTime, startTime] : moves[i - 1].clocks);
    const lowTime = Math.max(10000, startTime / 10);

    function showClocks(clocks, active) {
      sides.forEach((side, i) => {
        side.clock.textContent = clockText(clocks[i]);
        side.clock.classList.toggle("low", clocks[i] <= lowTime);
        side.node.classList.toggle("active", active === i);
      });
    }

    // Lets one clock run from its old to its new time while the move is shown.
    function runClock(i, target, time, stopped) {
      const from = clocksAt(i)[i % 2];
      const clocks = [...clocksAt(i)];
      const began = performance.now();
      return new Promise((done) => {
        function tick(now) {
          if (stopped()) return done();
          const part = Math.min(1, Math.max(0, (now - began) / time));
          clocks[i % 2] = from + (target - from) * part;
          showClocks(clocks, i % 2);
          if (part < 1) requestAnimationFrame(tick);
          else done();
        }
        requestAnimationFrame(tick);
      });
    }

    /* The strip above the board: time control, opening and stage of the game */
    const phases = ["Opening", "Development", "Middlegame", "Endgame"];
    const phaseList = el("ol", { class: "phases" }, phases.map((phase) => el("li", {}, phase)));
    strip.replaceChildren(
      el("p", {}, el("b", {}, `${game.timeControl.category} ${game.timeControl.name}`), ` ${game.opening}`),
      phaseList);
    function showPhase() {
      const now = phases.indexOf(index === 0 ? "Opening" : moves[index - 1].phase);
      [...phaseList.children].forEach((item, i) => {
        item.classList.toggle("done", i < now);
        if (i === now) item.setAttribute("aria-current", "step");
        else item.removeAttribute("aria-current");
      });
    }

    /* Move history */
    const moveButtons = [];
    history.replaceChildren();
    function addToHistory(i) {
      if (i % 2 === 0) history.append(el("tr", {}, el("td"), el("td")));
      const label = `${Math.floor(i / 2) + 1}${i % 2 === 0 ? "." : "..."} `;
      const button = el("button", { type: "button", class: "move", title: "Show this position", onclick: () => jump(i + 1) },
        el("span", {}, label), moves[i].san);
      moveButtons.push(button);
      history.lastChild.children[i % 2].append(button);
    }
    function showHistory() {
      while (moveButtons.length < reached) addToHistory(moveButtons.length);
      moveButtons.forEach((button, i) => {
        if (i === index - 1) button.setAttribute("aria-current", "true");
        else button.removeAttribute("aria-current");
      });
      // Scrolls only this box. scrollIntoView would move the whole page as well.
      const row = index === 0 ? null : moveButtons[index - 1].closest("tr");
      historyBox.scrollTop = row ? row.offsetTop - historyBox.clientHeight / 2 : 0;
    }

    /* Controls */
    const control = (label, icon, action) =>
      el("button", { type: "button", class: "quiet icon", "aria-label": label, title: label, onclick: action }, icon);
    const first = control("First move", "⏮", () => jump(0));
    const previous = control("Previous move", "◀", () => jump(index - 1));
    const playButton = el("button", { type: "button", onclick: togglePlay });
    const next = control("Next move", "▶", () => jump(index + 1));
    const last = control("Latest move", "⏭", () => jump(reached));
    const speeds = toggle("Speed", [[0.5, "½×"], [1, "1×"], [2, "2×"], [4, "4×"]], speed, (value) => { speed = value; });
    const toResult = el("button", { type: "button", class: "quiet", onclick: showResult });
    controls.replaceChildren(
      el("h2", {}, "Moves"),
      el("div", { class: "step-buttons" }, first, previous, playButton, next, last), speeds, toResult);

    function refresh() {
      first.disabled = previous.disabled = index === 0;
      next.disabled = last.disabled = index >= reached;
      playButton.textContent = playing ? "Pause" : index === moves.length ? "Play again" : "Play";
      toResult.textContent = ended ? "Show result" : "Skip to result";
      showPhase();
      showHistory();
    }

    // Shows any position that was already revealed, without an animation.
    function jump(target) {
      run++;
      playing = false;
      index = Math.min(reached, Math.max(0, target));
      const move = moves[index - 1];
      board.show(squaresAt(index));
      board.mark(move, Boolean(move) && move.san.endsWith("#"));
      const over = index === moves.length;
      showClocks(over ? game.clocks : clocksAt(index), over ? -1 : index % 2);
      refresh();
    }

    function togglePlay() {
      if (playing) return jump(index);
      if (index === moves.length) jump(0);
      playing = true;
      refresh();
      playOn();
    }

    async function playOn() {
      const mine = ++run;
      const stopped = () => mine !== run || !arena.isConnected; // also when the visitor leaves the screen
      while (index < moves.length) {
        const move = moves[index];
        const special = move.check !== undefined || move.rook || index < 6;
        const time = (pace * (special ? 1.5 : 1)) / speed;
        const mover = index % 2;
        const spentTo = clocksAt(index)[mover] - move.spentMs; // before the extra seconds are added
        await Promise.all([
          board.play(move, squaresAt(index), time, stopped),
          runClock(index, spentTo, time * 0.72, stopped),
        ]);
        if (stopped()) return;
        index++;
        reached = Math.max(reached, index);
        showClocks(move.clocks, index === moves.length ? -1 : index % 2);
        refresh();
        await wait(time * 0.28);
        if (stopped()) return;
      }
      // When time ran out, the player to move still had their clock running.
      const mover = index % 2;
      if (game.clocks[mover] !== clocksAt(index)[mover]) await runClock(index, game.clocks[mover], 1400, stopped);
      if (stopped()) return;
      showClocks(game.clocks, -1);
      playing = false;
      refresh();
      await wait(1500);
      if (!stopped() && !ended) showResult();
    }

    /* Result */
    function showResult() {
      ended = true;
      reached = moves.length;
      jump(moves.length);
      fillSummary();
      setStage("result", [board.node]);
      summary.querySelector("h1").focus({ preventScroll: true });
    }

    function fillSummary() {
      const draw = match.result === "draw";
      const gained = { player1: match.points, player2: -match.points, draw: 0 }[match.result];
      const card = (player, change, color, role) =>
        el("div", { class: "finalist " + role.toLowerCase().replace(" ", "-") },
          avatar(player.username),
          el("div", {},
            el("span", {}, `${role}, ${color}`),
            el("a", { class: "name", href: playerUrl(player.username) }, player.username)),
          el("p", {}, el("b", {}, number(player.score)), change === 0 ? "No change" : signed(change)));
      const white = card(match.player1, gained, "White", draw ? "Draw" : gained > 0 ? "Winner" : "Runner-up");
      const black = card(match.player2, draw ? 0 : -gained, "Black", draw ? "Draw" : gained < 0 ? "Winner" : "Runner-up");
      const figure = (label, value) => el("div", {}, el("dt", {}, label), el("dd", {}, value));
      const winner = draw ? "The match is a draw" : `${match[match.result].username} wins`;

      summary.replaceChildren(
        el("p", { class: "ending" }, game.title),
        el("h1", { tabindex: -1 }, winner),
        el("p", { class: "why" }, game.explanation),
        el("div", { class: "finalists" }, match.result === "player2" ? [black, white] : [white, black]),
        el("dl", { class: "figures" },
          figure("Result", draw ? "½–½" : gained > 0 ? "1–0" : "0–1"),
          figure("Moves", Math.ceil(moves.length / 2)),
          figure("Match time", clockText(Math.max(20000, game.durationMs))),
          figure("Time control", game.timeControl.name)),
        el("div", { class: "highlight" },
          el("h2", {}, "Match highlight"),
          el("p", {}, game.highlight.text),
          el("button", { type: "button", class: "quiet", onclick: () => review(game.highlight.move + 1) }, "See this move")),
        el("div", { class: "actions" },
          el("button", { type: "button", onclick: playAgain }, "Rematch"),
          el("button", { type: "button", class: "quiet", onclick: () => review(moves.length) }, "Review the moves"),
          el("button", { type: "button", class: "quiet", onclick: showScreen }, "New match")),
        rematchError);
    }

    const rematchError = errorLine();
    const playAgain = (event) => runAction(event.currentTarget, rematchError, start);

    function review(target) {
      setStage("play", [board.node]);
      jump(target);
    }

    // Everything is ready, so open the curtain. The panels show the scores from before this match.
    sides.forEach((side) => { if (side.next) side.show(side.next); }); // a rematch
    sides[0].next = match.player1;
    sides[1].next = match.player2;
    const came = arena.dataset.stage;
    board.show(game.start);
    board.mark(null);
    showClocks(clocksAt(0), 0);
    refresh();
    setStage("play", came === "setup" ? sides.map((side) => side.node) : [board.node]);
    arena.classList.add("opening");
    const mine = ++run;
    setTimeout(() => {
      arena.classList.remove("opening");
      if (mine === run && playing) playOn();
    }, calmMotion.matches ? 300 : 1700);

  }

  const title = heading("Play a match",
    "The club program plays a full game of chess for your two players, and the way it ends decides the result.");
  return [title, arena];
}
