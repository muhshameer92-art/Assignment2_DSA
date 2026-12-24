// app.js: draws the screens and reacts to clicks.
//
// How it works:
//   1. The address after # picks the screen, for example #/player/ALI.
//   2. showScreen() runs that screen's function, which gets data from api.js
//      and returns the elements to show.
//   3. After a change (register, remove, match) we load fresh data again.

const screenBox = document.getElementById("screen");

/* ---------- Small helpers ---------- */

// Creates an element: el("p", { class: "hint" }, "Hello").
// Text is always added as plain text, so a username can never run as HTML.
function el(tag, attributes = {}, ...children) {
  const node = document.createElement(tag);
  for (const [name, value] of Object.entries(attributes)) {
    if (name.startsWith("on")) node.addEventListener(name.slice(2), value); // onclick, onsubmit...
    else if (value === true) node.setAttribute(name, "");
    else if (value !== false && value != null) node.setAttribute(name, value);
  }
  node.append(...children.flat().filter((child) => child != null));
  return node;
}

function pawn(className) {
  const svgNs = "http://www.w3.org/2000/svg"; // SVG elements need their own namespace
  const svg = document.createElementNS(svgNs, "svg");
  svg.setAttribute("class", "pawn " + className);
  svg.setAttribute("aria-hidden", "true");
  const use = document.createElementNS(svgNs, "use");
  use.setAttribute("href", "#pawn");
  svg.append(use);
  return svg;
}

// 12 becomes "+12" and -5 becomes "−5" (with a real minus sign).
const signed = (n) => (n > 0 ? "+" + n : number(n));
const number = (n) => String(n).replace("-", "−");
const plural = (n, word) => `${n} ${word}${n === 1 ? "" : "s"}`;

const playerUrl = (username) => "#/player/" + encodeURIComponent(username);
const playerLink = (p) => el("a", { class: "name", href: playerUrl(p.username) }, p.username);

let toastTimer;
function toast(message) {
  const box = document.getElementById("toast");
  box.textContent = message;
  box.classList.add("show");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => box.classList.remove("show"), 4000);
}

// Runs an action for a form. Shows any error in errorBox and stops double clicks.
async function runAction(button, errorBox, action) {
  errorBox.textContent = "";
  button.disabled = true;
  try {
    await action();
  } catch (error) {
    errorBox.textContent = error.message;
  }
  button.disabled = false;
}

const errorLine = () => el("p", { class: "error", role: "alert" });

function heading(title, text) {
  return el("div", { class: "heading" }, el("h1", {}, title), text ? el("p", {}, text) : null);
}

// A pair of buttons where one is always selected.
function toggle(label, options, selected, onPick) {
  const buttons = options.map(([value, text]) =>
    el("button", {
      type: "button",
      "aria-pressed": String(value === selected),
      onclick: () => {
        for (const b of buttons) b.setAttribute("aria-pressed", String(b.dataset.value === value));
        onPick(value);
      },
      "data-value": value,
    }, text));
  return el("div", { class: "toggle", role: "group", "aria-label": label }, buttons);
}

// Builds a table. Each column is { title, cell, class }, where cell(player, index)
// returns what to show. Columns with class "wide" are hidden on phones.
function playerTable(players, columns) {
  return el("table", {},
    el("thead", {}, el("tr", {}, columns.map((c) => el("th", { class: c.class, scope: "col" }, c.title)))),
    el("tbody", {}, players.map((p, i) =>
      el("tr", {}, columns.map((c) => el("td", { class: c.class }, c.cell(p, i)))))));
}

const columns = {
  name: { title: "Player", cell: playerLink },
  score: { title: "Score", class: "num", cell: (p) => number(p.score) },
  level: { title: "Level", class: "num", cell: (p) => p.level },
  played: { title: "Played", class: "num wide", cell: (p) => p.matchesPlayed },
  record: { title: "Won / drawn / lost", class: "num wide", cell: (p) => `${p.wins} / ${p.draws} / ${p.losses}` },
};

// A drop-down with every username.
function playerSelect(id, players, selected) {
  return el("select", { id, required: true },
    el("option", { value: "" }, "Choose a player"),
    players.map((p) => el("option", { value: p.username, selected: p.username === selected }, p.username)));
}

const needPlayers = (text) =>
  el("div", { class: "empty" }, el("p", {}, text), el("a", { class: "button", href: "#/roster" }, "Go to the roster"));

/* ---------- Remove player (used by the roster and the profile) ---------- */

const dialog = document.getElementById("remove-dialog");
const removeConfirm = document.getElementById("remove-confirm");
const removeError = document.getElementById("remove-error");
document.getElementById("remove-cancel").addEventListener("click", () => dialog.close());

function askToRemove(username, afterRemove) {
  document.getElementById("remove-title").textContent = `Remove ${username}?`;
  removeError.textContent = "";
  removeConfirm.onclick = () =>
    runAction(removeConfirm, removeError, async () => {
      await api.removePlayer(username);
      dialog.close();
      toast(`${username} removed.`);
      afterRemove();
    });
  dialog.showModal();
}

/* ---------- Screen: roster ---------- */

async function rosterScreen() {
  let players = await api.getPlayers();
  let range = null; // { from, to } while a username range is applied

  const summary = el("p", { class: "summary", role: "status" });
  const list = el("div");
  const search = el("input", { id: "search", type: "search", autocomplete: "off", oninput: draw });
  const from = el("input", { id: "range-from", autocomplete: "off", autocapitalize: "characters" });
  const to = el("input", { id: "range-to", autocomplete: "off", autocapitalize: "characters" });
  const rangeError = errorLine();
  const showButton = el("button", { class: "quiet" }, "Show range");
  const clearButton = el("button", { type: "button", class: "quiet", hidden: true, onclick: clearRange }, "Clear range");

  // Filters the loaded players by the search box and shows them.
  function draw() {
    const text = search.value.trim().toUpperCase();
    const shown = players.filter((p) => p.username.includes(text));
    summary.textContent = plural(shown.length, "player") + (range ? ` from ${range.from} to ${range.to}` : "");
    clearButton.hidden = !range;
    const removeColumn = {
      title: "",
      class: "action",
      cell: (p) => el("button", {
        type: "button",
        class: "text-danger",
        "aria-label": `Remove ${p.username}`,
        onclick: () => askToRemove(p.username, load),
      }, "Remove"),
    };
    list.replaceChildren(shown.length
      ? playerTable(shown, [columns.name, columns.score, columns.level, columns.played, columns.record, removeColumn])
      : el("p", { class: "empty" }, text || range
        ? "No players match. Try a shorter search or clear the range."
        : "No players yet. Register the first one."));
  }

  async function load() {
    try {
      players = range ? await api.getPlayersInRange(range.from, range.to) : await api.getPlayers();
      draw();
    } catch (error) {
      toast(error.message);
    }
  }

  function clearRange() {
    range = null;
    from.value = to.value = rangeError.textContent = "";
    load();
  }

  const rangeForm = el("form", {
    class: "row",
    onsubmit: (event) => {
      event.preventDefault(); // stop the browser from reloading the page
      runAction(showButton, rangeError, async () => {
        const wanted = { from: from.value.trim().toUpperCase(), to: to.value.trim().toUpperCase() };
        players = await api.getPlayersInRange(wanted.from, wanted.to);
        range = wanted;
        draw();
      });
    },
  },
    el("div", {}, el("label", { for: "range-from" }, "From"), from),
    el("div", {}, el("label", { for: "range-to" }, "To"), to),
    showButton, clearButton);

  const newName = el("input", {
    id: "new-name", autocomplete: "off", autocapitalize: "characters", maxlength: 20, "aria-describedby": "name-hint",
  });
  const registerError = errorLine();
  const registerButton = el("button", {}, "Register player");
  const registerForm = el("form", {
    class: "panel",
    onsubmit: (event) => {
      event.preventDefault();
      runAction(registerButton, registerError, async () => {
        const player = await api.registerPlayer(newName.value);
        newName.value = search.value = "";
        clearRange(); // so the new player is visible in the list
        toast(`${player.username} registered.`);
      });
    },
  },
    el("h2", {}, "New player"),
    el("label", { for: "new-name" }, "Username"),
    newName,
    el("p", { class: "hint", id: "name-hint" }, "Letters, digits, _ or -. Saved in capitals."),
    registerError,
    registerButton);

  draw();
  return [
    heading("Roster"),
    el("div", { class: "columns" },
      el("section", {},
        el("div", { class: "filters" },
          el("div", { class: "grow" }, el("label", { for: "search" }, "Search usernames"), search),
          rangeForm),
        rangeError,
        el("p", { class: "hint" }, "A range compares names as text, so A to C stops before CARL. Use A to CZ to include it."),
        summary,
        list),
      registerForm),
  ];
}

/* ---------- Screen: player profile ---------- */

async function profileScreen(username) {
  const [p, leaderboard] = await Promise.all([api.getPlayer(username), api.getLeaderboard("desc")]);
  const rank = leaderboard.findIndex((other) => other.id === p.id) + 1;

  // person.h: a level is 5 points, where a win is 1 point and a draw is half.
  const levelPoints = (p.wins + 0.5 * p.draws) % 5;

  const parts = [["Won", p.wins, "won"], ["Drawn", p.draws, "drawn"], ["Lost", p.losses, "lost"]];
  const record = p.matchesPlayed === 0
    ? el("p", { class: "empty" }, "No matches played yet.")
    : el("div", {},
      // Each part of the bar is as wide as its share of the matches.
      el("div", { class: "record-bar", "aria-hidden": "true" },
        parts.filter(([, count]) => count > 0).map(([, count, name]) =>
          el("span", { class: name, style: `flex-grow:${count}` }))),
      el("ul", { class: "record-key" }, parts.map(([label, count, name]) =>
        el("li", { class: name }, `${label} ${count}`))));

  const name = encodeURIComponent(p.username);
  return [
    el("a", { class: "back", href: "#/roster" }, "Back to roster"),
    el("div", { class: "profile-top" },
      pawn("light"),
      el("div", {},
        el("h1", {}, p.username),
        el("p", {}, `Player ID ${p.id}. Ranked ${rank} of ${leaderboard.length}.`))),
    el("dl", { class: "figures" },
      el("div", {}, el("dt", {}, "Score"), el("dd", {}, number(p.score))),
      el("div", {}, el("dt", {}, "Level"), el("dd", {}, p.level)),
      el("div", {}, el("dt", {}, "Matches played"), el("dd", {}, p.matchesPlayed))),
    el("h2", {}, "Match record"),
    record,
    el("h2", {}, `Progress to level ${p.level + 1}`),
    el("progress", { max: 5, value: levelPoints, "aria-label": `Progress to level ${p.level + 1}` }),
    el("p", { class: "hint" }, `${levelPoints} of 5 points. A win counts 1 and a draw counts half.`),
    el("div", { class: "actions" },
      el("a", { class: "button", href: "#/match/" + name }, "Play a match"),
      el("a", { class: "button quiet", href: "#/nearby/" + name }, "Find nearby opponents"),
      el("button", {
        type: "button",
        class: "text-danger",
        onclick: () => askToRemove(p.username, () => { location.hash = "#/roster"; }),
      }, "Remove player")),
  ];
}

/* ---------- Screen: leaderboard and top K ---------- */

async function leaderboardScreen() {
  const everyone = await api.getLeaderboard("desc");
  if (everyone.length === 0) {
    return [heading("Leaderboard"), needPlayers("There are no players to rank yet.")];
  }

  const highest = everyone[0];
  const lowest = everyone[everyone.length - 1];
  const list = el("div");
  const error = errorLine();
  let latest = 0; // ignores a slow reply if a newer choice was made

  // firstRank and step number the rows: 1, 2, 3... or 12, 11, 10...
  function draw(players, firstRank, step) {
    list.replaceChildren(playerTable(players, [
      { title: "Rank", class: "rank", cell: (p, i) => firstRank + i * step },
      columns.name, columns.score, columns.level, columns.record,
    ]));
  }

  async function showAll(order) {
    const mine = ++latest;
    error.textContent = "";
    try {
      const players = await api.getLeaderboard(order);
      if (mine !== latest) return;
      if (order === "asc") draw(players, players.length, -1);
      else draw(players, 1, 1);
    } catch (problem) {
      error.textContent = problem.message;
    }
  }

  const order = toggle("Order", [["desc", "Highest first"], ["asc", "Lowest first"]], "desc", showAll);

  const k = el("input", { id: "top-k", type: "number", min: 1, step: 1, value: 5, inputmode: "numeric" });
  const topButton = el("button", { class: "quiet" }, "Show top");
  const topForm = el("form", {
    class: "row",
    novalidate: true, // we show our own message instead of the browser's
    onsubmit: (event) => {
      event.preventDefault();
      runAction(topButton, error, async () => {
        const wanted = checkedNumber(k.value);
        const mine = ++latest;
        const players = await api.getTopPlayers(wanted);
        if (mine !== latest) return;
        for (const b of order.children) b.setAttribute("aria-pressed", "false");
        draw(players, 1, 1);
        if (wanted > players.length) toast(`The club has ${plural(players.length, "player")}, showing all.`);
      });
    },
  },
    el("div", {}, el("label", { for: "top-k" }, "How many"), k),
    topButton);

  draw(everyone, 1, 1);
  return [
    heading("Leaderboard"),
    el("div", { class: "figures" },
      el("div", {}, el("span", {}, "Highest"), playerLink(highest), el("b", {}, number(highest.score))),
      el("div", {}, el("span", {}, "Lowest"), playerLink(lowest), el("b", {}, number(lowest.score)))),
    el("div", { class: "filters" }, order, topForm),
    error,
    list,
  ];
}

// Turns the text of a number box into a whole number above 0, or fails.
function checkedNumber(text) {
  const n = Number(text);
  if (!Number.isInteger(n) || n <= 0) throw new Error("Enter a whole number above 0.");
  return n;
}

/* ---------- Screen: conduct match ---------- */

async function matchScreen(username) {
  const players = await api.getPlayers();
  if (players.length < 2) return [heading("Play a match"), needPlayers("A match needs two registered players.")];

  // One side of the board. "outcome" is the area we fill in after the match.
  function side(id, label, color, selected) {
    const select = playerSelect(id, players, selected);
    const outcome = el("div", { class: "outcome" });
    const node = el("div", { class: "square " + color },
      pawn(color),
      el("label", { for: id }, label),
      select,
      outcome);
    select.addEventListener("change", clear);
    return { select, outcome, node };
  }

  // Clears the old result when another player is picked.
  function clear() {
    verdict.textContent = "";
    error.textContent = "";
    for (const s of [first, second]) {
      s.outcome.replaceChildren();
      s.node.classList.remove("winner");
    }
  }

  const known = players.some((p) => p.username === (username || "").toUpperCase());
  const first = side("player-1", "Player 1", "light", known ? username.toUpperCase() : "");
  const second = side("player-2", "Player 2", "dark", "");
  const error = errorLine();
  const verdict = el("p", { class: "verdict", role: "status" });
  const button = el("button", {}, "Play match");

  function drawOutcome(s, player, change) {
    s.outcome.replaceChildren(
      el("b", {}, number(player.score)),
      el("span", {}, change === 0 ? "No change" : signed(change)),
      el("a", { href: playerUrl(player.username) }, "View profile"));
  }

  const form = el("form", {
    novalidate: true,
    onsubmit: (event) => {
      event.preventDefault();
      clear();
      runAction(button, error, async () => {
        const name1 = first.select.value;
        const name2 = second.select.value;
        if (!name1 || !name2) throw new Error("Choose both players first.");
        if (name1 === name2) throw new Error("A player can't play against themselves. Pick two players.");

        const match = await api.playMatch(name1, name2);
        const change = { player1: match.points, player2: -match.points, draw: 0 }[match.result];
        drawOutcome(first, match.player1, change);
        drawOutcome(second, match.player2, change === 0 ? 0 : -change);
        first.node.classList.toggle("winner", match.result === "player1");
        second.node.classList.toggle("winner", match.result === "player2");
        verdict.textContent = match.result === "draw"
          ? "It's a draw."
          : `${match[match.result].username} wins by ${match.points} points.`;
      });
    },
  },
    el("div", { class: "board" }, first.node, second.node),
    el("div", { class: "match-bar" }, button, verdict, error));

  return [
    heading("Play a match", "The club program picks the result at random: 30% player 1, 30% draw, 40% player 2."),
    form,
  ];
}

/* ---------- Screen: nearby opponents ---------- */

async function nearbyScreen(username) {
  const players = await api.getPlayers();
  if (players.length < 2) return [heading("Nearby opponents"), needPlayers("There are no opponents to compare yet.")];

  const chosen = (username || "").toUpperCase();
  const select = playerSelect("nearby-player", players, chosen);
  const k = el("input", { id: "nearby-k", type: "number", min: 1, step: 1, value: 3, inputmode: "numeric" });
  const button = el("button", {}, "Find opponents");
  const error = errorLine();
  const results = el("div", { role: "status" });

  async function find() {
    results.replaceChildren();
    if (!select.value) throw new Error("Choose a player first.");
    const wanted = checkedNumber(k.value);
    const [target, opponents] = await Promise.all([api.getPlayer(select.value), api.getNearby(select.value, wanted)]);
    results.replaceChildren(
      el("h2", {}, `Closest to ${target.username} (score ${number(target.score)})`),
      el("p", { class: "hint" }, wanted > opponents.length
        ? `Only ${plural(opponents.length, "opponent")} available, showing all.`
        : "A positive gap means they are ahead."),
      playerTable(opponents, [
        columns.name,
        columns.score,
        { title: "Score gap", class: "num", cell: (p) => signed(p.score - target.score) },
        { ...columns.level, class: "num wide" },
        columns.record,
      ]));
  }

  const form = el("form", {
    class: "row",
    novalidate: true,
    onsubmit: (event) => {
      event.preventDefault();
      runAction(button, error, find);
    },
  },
    el("div", { class: "grow" }, el("label", { for: "nearby-player" }, "Player"), select),
    el("div", {}, el("label", { for: "nearby-k" }, "How many"), k),
    button);

  if (select.value) await runAction(button, error, find); // opened from a profile
  return [heading("Nearby opponents", "Finds the players whose scores are closest."), form, error, results];
}

/* ---------- Screen: recent events ---------- */

async function recentScreen() {
  const list = el("div");
  const error = errorLine();
  let latest = 0;

  async function show(order) {
    const mine = ++latest;
    error.textContent = "";
    try {
      const players = await api.getEvents(order);
      if (mine !== latest) return;
      list.replaceChildren(players.length
        ? playerTable(players, [columns.name, columns.score, columns.level, columns.record])
        : needPlayers("Nothing has happened yet. Register a player to start."));
    } catch (problem) {
      error.textContent = problem.message;
    }
  }

  await show("newest");
  return [
    heading("Recent events", "Players move to the front when they register or play a match."),
    toggle("Order", [["newest", "Newest first"], ["oldest", "Oldest first"]], "newest", show),
    error,
    list,
  ];
}

/* ---------- Choosing the screen from the address ---------- */

const screens = {
  roster: rosterScreen,
  player: profileScreen,
  leaderboard: leaderboardScreen,
  match: matchScreen,
  nearby: nearbyScreen,
  recent: recentScreen,
};

let screenNumber = 0;

async function showScreen() {
  // "#/player/ALI" becomes name = "player" and argument = "ALI"
  const [, address = "roster", rawArgument = ""] = location.hash.split("/");
  const name = Object.hasOwn(screens, address) ? address : "roster";
  let argument = rawArgument;
  try {
    argument = decodeURIComponent(rawArgument);
  } catch {
    // A badly typed address. Use it as it is.
  }

  const menuName = name === "player" ? "roster" : name;
  for (const link of document.querySelectorAll("nav a")) {
    if (link.hash === "#/" + menuName) link.setAttribute("aria-current", "page");
    else link.removeAttribute("aria-current");
  }

  const mine = ++screenNumber;
  let content;
  try {
    content = await screens[name](argument);
  } catch (error) {
    content = [
      heading(error.code === "not_found" ? "Player not found" : "This screen didn't load", error.message),
      el("div", { class: "actions" },
        el("button", { type: "button", onclick: showScreen }, "Try again"),
        el("a", { class: "button quiet", href: "#/roster" }, "Go to the roster")),
    ];
  }
  if (mine !== screenNumber) return; // the user already moved to another screen

  screenBox.className = "screen-" + name;
  screenBox.replaceChildren(...content);
  document.title = screenBox.querySelector("h1").textContent + " | Chess club portal";
  window.scrollTo(0, 0);
  if (mine > 1) screenBox.focus({ preventScroll: true }); // tells screen readers the page changed
}

document.getElementById("sample-note").hidden = !USE_SAMPLE_DATA;
window.addEventListener("hashchange", showScreen);
showScreen();
