# JSON routes for the club page

The page (`web/`) calls these routes when `USE_SAMPLE_DATA` in `api.js` is `false`.
The C++ server should serve the `web/` folder at `/` and these routes at `/api`.

Items marked **(guess)** are not decided by the C++ code. Change them here and in `api.js` together.

## Shared formats

**Player**: the fields of the `person` class.

```json
{ "id": 3, "username": "SARA", "score": 45, "level": 2,
  "matchesPlayed": 11, "wins": 6, "losses": 3, "draws": 2 }
```

**List**: every route that returns several players uses the same shape, already in the right order.

```json
{ "players": [ { "id": 3, "username": "SARA", "...": "..." } ] }
```

An empty list is `{ "players": [] }` with status 200, not an error.

**Error**: any status of 400 or above. The page shows `message` to the user. **(guess)**

```json
{ "error": { "code": "not_found", "message": "Player not found!" } }
```

**Usernames** follow `clubManager`: spaces around the name are removed, a-z become capitals, and spaces inside are allowed.
So `ali khan` is stored and returned as `ALI KHAN`. An empty name or one with control characters is refused with `invalid_username`.

In a path, usernames are percent-encoded: `/api/players/ALI%20KHAN`. A `/` in a name arrives as `%2F`.
Browsers treat `.` and `..` in a path as folder steps, even when encoded, so the server should also refuse
these two names on `POST /api/players` with `invalid_username`. **(guess)**

## Routes

| Route | C++ function | Success | Errors |
| --- | --- | --- | --- |
| `GET /api/players` | `revealDirectory` | 200, list A to Z | |
| `GET /api/players?from=A&to=M` | `revealDirectoryRange` | 200, list A to Z | 400 `invalid_range` |
| `GET /api/players/{username}` | `revealPlayerByHash` | 200, player | 404 `not_found` |
| `POST /api/players` | `registerPlayer` | 201, player | 400 `invalid_username`, 409 `username_taken`, 409 `club_full` |
| `DELETE /api/players/{username}` | `removePlayer` | 200, the removed player | 404 `not_found` |
| `GET /api/leaderboard?order=desc` | `revealLeaderBoardDescending` | 200, list | 400 `invalid_order` |
| `GET /api/leaderboard?order=asc` | `revealLeaderBoard` | 200, list | 400 `invalid_order` |
| `GET /api/leaderboard/top?k=5` | `revealTopK` | 200, list | 400 `invalid_k` |
| `GET /api/players/{username}/nearby?k=3` | `revealNearbyPlayers` | 200, list, nearest first | 400 `invalid_k`, 404 `not_found` |
| `GET /api/time-controls` | `timeControl::presets` | 200, presets and limits | |
| `POST /api/matches` | `conductMatch` | 200, match result | 400 `same_player`, 400 `invalid_time`, 404 `not_found` |
| `GET /api/events?order=newest` | `revealNoticeBoard` | 200, list, head to tail | 400 `invalid_order` |
| `GET /api/events?order=oldest` | `revealNoticeBoardBackward` | 200, list, tail to head | 400 `invalid_order` |

The paths, status codes and error codes are all **(guess)**.

### Request bodies

Sent with `Content-Type: application/json`.

`POST /api/players` (score, wins, losses and draws start at 0, as in the console menu)

```json
{ "username": "sara" }
```

`POST /api/matches`

```json
{ "player1": "SARA", "player2": "ALI", "timeControl": { "minutes": 3, "increment": 2 } }
```

`player1` plays White. `timeControl` may be left out, which gives 5 minutes and no increment.
`minutes` is 1 to 60 for each player, `increment` is 0 to 60 seconds added after every move.

### Time controls

```json
{ "presets": [ { "minutes": 1, "increment": 0, "name": "1+0", "category": "Bullet" } ],
  "maxMinutes": 60, "maxIncrement": 60 }
```

### Match result

```json
{ "result": "player1", "points": 17, "player1": { "...": "..." }, "player2": { "...": "..." }, "game": { "...": "..." } }
```

- `result` is `"player1"`, `"player2"` (the winner) or `"draw"`.
- `points` is what the winner gained and the loser lost: 10 to 30, or 0 for a draw.
- `player1` and `player2` are full player objects **after** the match.
- `game` is the game of chess that decided the result.

### Game

Squares are numbered 0 to 63 from a8 to h1, row by row. A board is a text of 64 letters:
`PNBRQK` for White, `pnbrqk` for Black and `.` for an empty square.
Clocks are `[White, Black]` in milliseconds.

```json
{ "timeControl": { "minutes": 3, "increment": 2, "name": "3+2", "category": "Blitz" },
  "opening": "Ruy Lopez",
  "ending": "checkmate", "title": "Checkmate", "explanation": "SARA checkmated ALI. ...",
  "highlight": { "move": 30, "text": "16. Nxd8: SARA took a queen and ..." },
  "durationMs": 312000, "clocks": [41000, 52800], "start": "rnbqkbnrpppppppp...",
  "moves": [ { "san": "e4", "phase": "Opening", "from": 52, "to": 36, "spentMs": 900,
               "clocks": [181100, 180000], "squares": "rnbqkbnrpppppppp..." } ] }
```

- `ending` is `checkmate`, `timeout`, `stalemate`, `repetition`, `fifty_moves`, `insufficient_material` or
  `timeout_draw` (time ran out, but the other player has only a king).
- `highlight.move` counts from 0 in `moves`.
- Some moves have more fields: `captured` (the square of the piece that was taken), `check` (the square of the king
  in check) and `rook` (`from` and `to` of the rook when castling).
- When time runs out, the late move is not in `moves`, and `clocks` shows 0 for that player.

## Behaviour worth knowing

- **Range:** `to` is compared as text, so a range from `A` to `C` leaves out `CARL`. `from` and `to` are both required; if only one is sent, answer 400 `invalid_range`. **(guess)**
- **k:** must be a whole number above 0. If k is larger than the number of players, return all of them.
- **Ties:** on equal scores the leaderboard (AVL tree) puts the higher level and then the higher ID first, while top K (max heap) puts the lower ID first. The sample data copies both, so the two lists can disagree on tied players.
- **Recent events:** the notice board stores players, not a history of what happened. The most recently registered or matched player is first. After a match, player 2 is first and player 1 second.
