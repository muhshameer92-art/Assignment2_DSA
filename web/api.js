// api.js: the only file that knows where the data comes from.
//
// The screens in app.js call functions such as api.getPlayer("ALI").
// Every function returns a Promise (a value that arrives later), so app.js
// writes "await api.getPlayer(...)" and does not care which version runs:
//   sampleApi  keeps players in memory, for trying the page without a server
//   serverApi  asks the C++ server, using the routes in API.md

const USE_SAMPLE_DATA = false; // set to true to try the page without the C++ server

// An error with a message that is safe to show to the user.
class ApiError extends Error {
  constructor(code, message) {
    super(message);
    this.code = code;
  }
}

// The same clean-up as cleanName() in ClubManager.h: removes spaces around the
// name and capitalizes a-z. Other letters, such as é, stay as they are.
function cleanName(name) {
  return name.replace(/^[ \t\r\n]+|[ \t\r\n]+$/g, "").replace(/[a-z]/g, (letter) => letter.toUpperCase());
}

/* ---------- Version 1: the C++ server ---------- */

async function request(method, path, body) {
  let response;
  try {
    response = await fetch("/api" + path, {
      method: method,
      headers: body ? { "Content-Type": "application/json" } : {},
      body: body ? JSON.stringify(body) : undefined,
    });
  } catch {
    throw new ApiError("offline", "Can't reach the club server. Check that it is running, then try again.");
  }

  let data = null;
  try {
    data = await response.json();
  } catch {
    // The reply was not JSON. Handled just below.
  }
  if (!response.ok || data === null) {
    const error = (data && data.error) || {};
    throw new ApiError(error.code || "server_error", error.message || "The club server sent an unexpected reply.");
  }
  return data;
}

// Makes a username safe to put inside a URL.
const inUrl = encodeURIComponent;

const serverApi = {
  getPlayers: async () => (await request("GET", "/players")).players,
  getPlayersInRange: async (from, to) =>
    (await request("GET", `/players?from=${inUrl(from)}&to=${inUrl(to)}`)).players,
  getPlayer: (username) => request("GET", `/players/${inUrl(username)}`),
  registerPlayer: (username) => request("POST", "/players", { username }),
  removePlayer: (username) => request("DELETE", `/players/${inUrl(username)}`),
  getLeaderboard: async (order) => (await request("GET", `/leaderboard?order=${order}`)).players,
  getTopPlayers: async (k) => (await request("GET", `/leaderboard/top?k=${k}`)).players,
  getNearby: async (username, k) =>
    (await request("GET", `/players/${inUrl(username)}/nearby?k=${k}`)).players,
  playMatch: (player1, player2) => request("POST", "/matches", { player1, player2 }),
  getEvents: async (order) => (await request("GET", `/events?order=${order}`)).players,
};

/* ---------- Version 2: sample data ---------- */
// This copies the rules in ClubManager.h with plain arrays.
// Changes last until the page is reloaded.

const CLUB_CAPACITY = 101; // M in HashTable.h

const samplePlayers = [
  { id: 1, username: "ZAIN", score: -25, wins: 3, losses: 4, draws: 3 },
  { id: 2, username: "SARA", score: 153, wins: 10, losses: 3, draws: 6 },
  { id: 3, username: "ALI", score: 46, wins: 6, losses: 4, draws: 3 },
  { id: 4, username: "KNIGHT RIDER", score: -49, wins: 3, losses: 6, draws: 3 },
  { id: 5, username: "HINA", score: -22, wins: 2, losses: 3, draws: 2 },
  { id: 6, username: "OMAR", score: -74, wins: 3, losses: 6, draws: 4 },
  { id: 7, username: "BISHOP7", score: 36, wins: 9, losses: 6, draws: 2 },
  { id: 8, username: "FATIMA", score: -100, wins: 1, losses: 6, draws: 1 },
  { id: 9, username: "ROOKIE", score: -12, wins: 6, losses: 7, draws: 6 },
  { id: 10, username: "MARYAM", score: 47, wins: 5, losses: 3, draws: 2 },
  { id: 11, username: "DANIYAL", score: 0, wins: 0, losses: 0, draws: 0 },
  { id: 12, username: "NOOR", score: 0, wins: 0, losses: 0, draws: 0 },
];

// The notice board as a list of player IDs. The first one is the head.
let noticeBoard = [3, 2, 9, 5, 7, 4, 10, 6, 8, 1, 12, 11];
let nextId = 13;

// Adds the two fields that person.h works out, and copies the player
// so that the screens can't change our stored data by accident.
function toPlayer(p) {
  return {
    ...p,
    matchesPlayed: p.wins + p.losses + p.draws,
    level: Math.floor((p.wins + 0.5 * p.draws) / 5 + 1),
  };
}

function findSample(username) {
  const name = cleanName(username);
  const found = samplePlayers.find((p) => p.username === name);
  if (!found) throw new ApiError("not_found", `${name || "That player"} is not registered.`);
  return found;
}

function checkK(k) {
  if (!Number.isInteger(k) || k <= 0) throw new ApiError("invalid_k", "Enter a whole number above 0.");
}

function moveToFront(id) {
  noticeBoard = [id, ...noticeBoard.filter((other) => other !== id)];
}

const byName = (a, b) => (a.username < b.username ? -1 : 1);

// Lowest first, like compositeKey in LeaderBoard.h: score, then level, then ID.
const byLeaderboardKey = (a, b) => a.score - b.score || a.level - b.level || a.id - b.id;

// Highest first, like ranksHigher in MaxHeap.h: score, then the lower ID.
const byHeapRank = (a, b) => b.score - a.score || a.id - b.id;

const sampleApi = {
  async getPlayers() {
    return samplePlayers.map(toPlayer).sort(byName);
  },

  async getPlayersInRange(from, to) {
    const low = cleanName(from);
    const high = cleanName(to);
    if (!low || !high) throw new ApiError("invalid_range", "Fill in both From and To.");
    if (low > high) throw new ApiError("invalid_range", "From must come before To in the alphabet.");
    return (await this.getPlayers()).filter((p) => p.username >= low && p.username <= high);
  },

  async getPlayer(username) {
    return toPlayer(findSample(username));
  },

  async registerPlayer(username) {
    const name = cleanName(username);
    if (name === "") throw new ApiError("invalid_username", "Enter a username.");
    if (/[\x00-\x1f\x7f]/.test(name)) {
      throw new ApiError("invalid_username", "A username can't contain tabs, line breaks or control characters.");
    }
    if (name === "." || name === "..") { // these have a special meaning in web addresses
      throw new ApiError("invalid_username", "A username can't be only . or ..");
    }
    if (samplePlayers.some((p) => p.username === name)) {
      throw new ApiError("username_taken", `${name} is already taken. Try another username.`);
    }
    if (samplePlayers.length >= CLUB_CAPACITY) {
      throw new ApiError("club_full", `The club is full (${CLUB_CAPACITY} players). Remove a player first.`);
    }
    const player = { id: nextId++, username: name, score: 0, wins: 0, losses: 0, draws: 0 };
    samplePlayers.push(player);
    moveToFront(player.id);
    return toPlayer(player);
  },

  async removePlayer(username) {
    const player = findSample(username);
    samplePlayers.splice(samplePlayers.indexOf(player), 1);
    noticeBoard = noticeBoard.filter((id) => id !== player.id);
    return toPlayer(player);
  },

  async getLeaderboard(order) {
    const lowestFirst = samplePlayers.map(toPlayer).sort(byLeaderboardKey);
    return order === "asc" ? lowestFirst : lowestFirst.reverse();
  },

  async getTopPlayers(k) {
    checkK(k);
    return samplePlayers.map(toPlayer).sort(byHeapRank).slice(0, k);
  },

  // Same walk as K_nearby_Helper in LeaderBoard.h: start at the player and
  // step outwards, taking whichever neighbour has the closer score.
  async getNearby(username, k) {
    const target = findSample(username);
    checkK(k);
    const ranked = await this.getLeaderboard("asc");
    const position = ranked.findIndex((p) => p.id === target.id);
    let below = position - 1;
    let above = position + 1;
    const nearby = [];
    while (nearby.length < k && (below >= 0 || above < ranked.length)) {
      const gapBelow = below >= 0 ? target.score - ranked[below].score : Infinity;
      const gapAbove = above < ranked.length ? ranked[above].score - target.score : Infinity;
      nearby.push(gapBelow <= gapAbove ? ranked[below--] : ranked[above++]);
    }
    return nearby;
  },

  // Same chances as conductMatch: 30% player 1, 30% draw, 40% player 2.
  async playMatch(username1, username2) {
    const p1 = findSample(username1);
    const p2 = findSample(username2);
    if (p1 === p2) throw new ApiError("same_player", "A player can't play against themselves. Pick two players.");

    const chance = Math.random();
    let points = 10 + Math.floor(Math.random() * 21); // 10 to 30
    let result;
    if (chance >= 0.3 && chance < 0.6) {
      result = "draw";
      points = 0;
      p1.draws++;
      p2.draws++;
    } else {
      result = chance < 0.3 ? "player1" : "player2";
      const [winner, loser] = result === "player1" ? [p1, p2] : [p2, p1];
      winner.wins++;
      winner.score += points;
      loser.losses++;
      loser.score -= points;
    }
    moveToFront(p1.id);
    moveToFront(p2.id);
    return { result, points, player1: toPlayer(p1), player2: toPlayer(p2) };
  },

  async getEvents(order) {
    const list = noticeBoard.map((id) => toPlayer(samplePlayers.find((p) => p.id === id)));
    return order === "oldest" ? list.reverse() : list;
  },
};

const api = USE_SAMPLE_DATA ? sampleApi : serverApi;
