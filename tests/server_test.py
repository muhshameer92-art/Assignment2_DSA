"""Tests every route of the web server, including the error cases.

Build ChessServer first, then run from the repository folder:
    python tests/server_test.py ChessServer/ChessServer

It starts its own copy of the server in a temporary folder on port 8099,
so your saved club is not touched.
"""
import http.client
import json
import os
import subprocess
import sys
import tempfile
import threading
import time
from urllib.parse import quote

PORT = 8099
failures = 0


def check(passed, what):
    global failures
    if not passed:
        failures += 1
        print("FAILED:", what)


def send(method, path, body=None, headers=None):
    """Sends one request and returns (status, reply)."""
    connection = http.client.HTTPConnection("127.0.0.1", PORT, timeout=20)
    if headers is None:
        headers = {"Content-Type": "application/json"} if body is not None else {}
    if body is not None and not isinstance(body, (str, bytes)):
        body = json.dumps(body)
    connection.request(method, path, body, headers)
    response = connection.getresponse()
    text = response.read()
    connection.close()
    try:
        return response.status, json.loads(text)
    except ValueError:
        return response.status, text


def names(path):
    status, reply = send("GET", path)
    check(status == 200, f"{path} answers 200, got {status}")
    return [player["username"] for player in reply["players"]]


def expect_error(method, path, status, code, body=None, headers=None):
    got_status, reply = send(method, path, body, headers)
    got_code = reply["error"]["code"] if isinstance(reply, dict) and "error" in reply else reply
    check((got_status, got_code) == (status, code),
          f"{method} {path[:60]} {str(body)[:60]}: expected {status} {code}, got {got_status} {got_code}")
    if isinstance(reply, dict) and "error" in reply:
        check(reply["error"]["message"] != "", f"{method} {path[:60]} has a message")


def start_server(program, web_folder, folder):
    server = subprocess.Popen([program, str(PORT), web_folder], cwd=folder,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    lines = []

    def read_output():
        for line in server.stdout:
            lines.append(line)

    threading.Thread(target=read_output, daemon=True).start()
    for _ in range(100):
        if any("Open http" in line for line in lines) or server.poll() is not None:
            break
        time.sleep(0.1)
    return server, lines


def test_empty_club():
    for path in ["/api/players", "/api/leaderboard", "/api/leaderboard/top?k=3", "/api/events"]:
        check(names(path) == [], f"{path} is an empty list")
    expect_error("GET", "/api/players/ALI", 404, "not_found")


def test_register_and_find():
    status, player = send("POST", "/api/players", {"username": " ali "})
    check(status == 201, "register answers 201")
    check(player == {"id": 1, "username": "ALI", "score": 0, "level": 1, "matchesPlayed": 0,
                     "wins": 0, "losses": 0, "draws": 0}, f"new player's fields: {player}")
    for name in ["sara", "omar khan", "a/b", "50% off?#&", "é", 'quo"te\\', "x/nearby"]:
        status, player = send("POST", "/api/players", {"username": name})
        check(status == 201, f"register {name}")
        # every name must be reachable through its own address
        check(send("GET", "/api/players/" + quote(name, safe="")) == (200, player), f"find {name}")
        check(send("GET", f"/api/players/{quote(name, safe='')}/nearby?k=1")[0] == 200, f"nearby {name}")
    check(names("/api/players")[1] == "A/B", "names come back in capitals, A to Z")

    expect_error("POST", "/api/players", 409, "username_taken", {"username": "Ali"})
    for bad in ["", "   ", ".", " .. ", "a\nb", "x" * 101]:
        expect_error("POST", "/api/players", 400, "invalid_username", {"username": bad})
    for bad in ["", "{", "[]", "5", "null", "{}", '{"username": 5}', '{"username": null}', b'{"username": "\xff"}']:
        expect_error("POST", "/api/players", 400, "invalid_json", bad, {"Content-Type": "application/json"})
    for kind in ["text/plain", "application/x-www-form-urlencoded"]:
        expect_error("POST", "/api/players", 415, "unsupported_type", '{"username": "z"}', {"Content-Type": kind})


def test_remove():
    for name in ["a/b", "50% off?#&", "é", 'quo"te\\', "x/nearby"]:
        status, player = send("DELETE", "/api/players/" + quote(name, safe=""))
        check(status == 200 and player["id"] > 0, f"remove {name}")
        expect_error("GET", "/api/players/" + quote(name, safe=""), 404, "not_found")
    expect_error("DELETE", "/api/players/NOBODY", 404, "not_found")
    check(names("/api/players") == ["ALI", "OMAR KHAN", "SARA"], "three players are left")


def test_range():
    check(names("/api/players?from=ali&to=omar%20khan") == ["ALI", "OMAR KHAN"], "range")
    check(names("/api/players?from=T&to=Z") == [], "empty range")
    for query in ["from=Z&to=A", "from=A", "to=A", "from=&to=Z"]:
        expect_error("GET", "/api/players?" + query, 400, "invalid_range")


def check_game(match):
    """The game in the reply must fit the result of the match."""
    game = match["game"]
    check(len(game["moves"]) > 0 and len(game["start"]) == 64, "the game has moves")
    winner = {"player1": 0, "player2": 1, "draw": None}[match["result"]]
    mated = game["moves"][-1]["san"].endswith("#")
    check(mated == (game["ending"] == "checkmate"), f"ending: {game['ending']}")
    if mated:
        check((len(game["moves"]) - 1) % 2 == winner, "the player who gave checkmate wins")
    elif game["ending"] == "timeout":
        check(game["clocks"][1 - winner] == 0 < game["clocks"][winner], "the player without time loses")
    else:
        check(winner is None, f"{game['ending']} is a draw")
    check(game["explanation"] and game["highlight"]["text"], "the texts are there")


def test_time_controls():
    status, reply = send("GET", "/api/time-controls")
    check(status == 200 and [t["name"] for t in reply["presets"]] ==
          ["1+0", "2+1", "3+0", "3+2", "5+0", "10+0", "10+5", "15+10"], "time control presets")
    players = {"player1": "ali", "player2": "sara"}
    for minutes, increment, category in [(1, 0, "Bullet"), (3, 2, "Blitz"), (7, 3, "Blitz"), (8, 3, "Rapid")]:
        wanted = {"minutes": minutes, "increment": increment}
        status, match = send("POST", "/api/matches", {**players, "timeControl": wanted})
        got = match["game"]["timeControl"]
        check(status == 200 and got == {**wanted, "name": f"{minutes}+{increment}", "category": category},
              f"time control {got}")
        check_game(match)
    check(send("POST", "/api/matches", players)[1]["game"]["timeControl"]["name"] == "5+0", "5+0 when left out")
    for bad in [None, 5, {}, {"minutes": 5}, {"minutes": "5", "increment": 0}, {"minutes": 1.5, "increment": 0},
                {"minutes": 0, "increment": 0}, {"minutes": 61, "increment": 0}, {"minutes": 5, "increment": -1},
                {"minutes": 5, "increment": 61}, {"minutes": 10**12, "increment": 0}]:
        expect_error("POST", "/api/matches", 400, "invalid_time", {**players, "timeControl": bad})


def test_match():
    seen = set()
    for _ in range(80):
        before = {name: send("GET", "/api/players/" + name)[1] for name in ["ALI", "SARA"]}
        status, match = send("POST", "/api/matches", {"player1": "ali", "player2": "sara"})
        check(status == 200, "match answers 200")
        seen.add(match["result"])
        check_game(match)
        points = match["points"]
        gained = {"player1": points, "player2": -points, "draw": 0}[match["result"]]
        check(points == 0 if match["result"] == "draw" else 10 <= points <= 30, f"points: {points}")
        check(match["player1"]["score"] == before["ALI"]["score"] + gained, "first player's score")
        check(match["player2"]["score"] == before["SARA"]["score"] - gained, "second player's score")
        check(match["player1"]["matchesPlayed"] == before["ALI"]["matchesPlayed"] + 1, "matches played")
        check(send("GET", "/api/players/SARA")[1] == match["player2"], "stored player equals the reply")
    check(seen == {"player1", "player2", "draw"}, f"all three results happen in 80 matches: {seen}")
    check(names("/api/events") == ["SARA", "ALI", "OMAR KHAN"], "newest event first")
    check(names("/api/events?order=oldest") == ["OMAR KHAN", "ALI", "SARA"], "oldest event first")

    expect_error("POST", "/api/matches", 400, "same_player", {"player1": "ali", "player2": " ALI"})
    expect_error("POST", "/api/matches", 404, "not_found", {"player1": "ali", "player2": "nobody"})
    expect_error("POST", "/api/matches", 400, "invalid_username", {"player1": "ali", "player2": ""})
    expect_error("POST", "/api/matches", 400, "invalid_json", {"player1": "ali"})


def test_rankings():
    scores = [p["score"] for p in send("GET", "/api/leaderboard")[1]["players"]]
    check(scores == sorted(scores, reverse=True), "leaderboard is highest first")
    ranked = names("/api/leaderboard?order=desc")
    check(names("/api/leaderboard?order=asc") == ranked[::-1], "ascending is the reverse")
    check(names("/api/leaderboard/top?k=1")[0] in ["ALI", "SARA", "OMAR KHAN"], "top 1")
    check(len(names("/api/leaderboard/top?k=2")) == 2, "top 2")
    check(len(names("/api/leaderboard/top?k=999999999")) == 3, "a large k gives everyone")
    check(len(names("/api/players/ali/nearby?k=1")) == 1, "one nearby player")
    check(sorted(names("/api/players/ali/nearby?k=50")) == ["OMAR KHAN", "SARA"], "nearby leaves out the player")
    for k in ["", "k=", "k=0", "k=-1", "k=abc", "k=1.5", "k=2x", "k=99999999999999999999"]:
        expect_error("GET", "/api/leaderboard/top?" + k, 400, "invalid_k")
        expect_error("GET", "/api/players/ALI/nearby?" + k, 400, "invalid_k")
    expect_error("GET", "/api/players/NOBODY/nearby?k=2", 404, "not_found")
    expect_error("GET", "/api/leaderboard?order=up", 400, "invalid_order")
    expect_error("GET", "/api/events?order=up", 400, "invalid_order")


def test_unusual_requests():
    for method, path in [("GET", "/api/nothing"), ("GET", "/api/players/ALI/other"),
                         ("DELETE", "/api/players/ALI/nearby"), ("PUT", "/api/players"), ("DELETE", "/api/players")]:
        expect_error(method, path, 404, "unknown_route")
    expect_error("GET", "/api/players", 403, "forbidden", headers={"Host": "evil.example"})
    check(send("GET", "/api/players", headers={"Host": f"localhost:{PORT}"})[0] == 200, "localhost is accepted")
    check(send("GET", "/api/players/" + "x" * 8000)[0] == 404, "long name is answered")
    check(send("GET", "/api/players/" + "x" * 9000)[0] == 414, "too long address is refused")
    try:
        check(send("POST", "/api/players", {"username": "x" * 100000})[0] == 413, "huge request is refused")
    except (ConnectionError, http.client.HTTPException):
        pass  # the server may close the connection before reading it all


def test_page():
    status, page = send("GET", "/")
    check(status == 200 and b"<script" in page, "the page is served at /")
    check(send("GET", "/api.js")[0] == 200, "the page's script is served")
    for path in ["/missing.html", "/../ChessServer/server.cpp", "/%2e%2e/ChessServer/server.cpp"]:
        check(send("GET", path)[0] in (400, 404), f"{path} is not served")


def test_overlapping_requests():
    """Eight clients at once must not lose, mix up or crash anything."""
    errors = []

    def client(number):
        for i in range(15):
            name = f"T{number}-{i}"
            statuses = [send("POST", "/api/players", {"username": name})[0],
                        send("POST", "/api/matches", {"player1": name, "player2": "ali"})[0],
                        send("GET", "/api/leaderboard")[0],
                        send("DELETE", "/api/players/" + name)[0]]
            if statuses != [201, 200, 200, 200]:
                errors.append((name, statuses))

    before = send("GET", "/api/players/ALI")[1]["matchesPlayed"]
    clients = [threading.Thread(target=client, args=(n,)) for n in range(8)]
    for thread in clients:
        thread.start()
    for thread in clients:
        thread.join()
    check(errors == [], f"overlapping requests: {errors[:3]}")
    check(send("GET", "/api/players/ALI")[1]["matchesPlayed"] == before + 120, "all 120 matches are counted")
    check(names("/api/players") == ["ALI", "OMAR KHAN", "SARA"], "every extra player is gone again")


def test_full_club():
    for i in range(98):
        send("POST", "/api/players", {"username": f"P{i}"})
    check(len(names("/api/players")) == 101, "the club holds 101 players")
    expect_error("POST", "/api/players", 409, "club_full", {"username": "one more"})


def main():
    program = os.path.abspath(sys.argv[1])
    web_folder = os.path.abspath("web")
    with tempfile.TemporaryDirectory() as folder:
        server, lines = start_server(program, web_folder, folder)
        try:
            for test in [test_empty_club, test_register_and_find, test_remove, test_range, test_match,
                         test_time_controls,
                         test_rankings, test_unusual_requests, test_page, test_overlapping_requests, test_full_club]:
                test()
            second, second_lines = start_server(program, web_folder, folder)
            check(second.wait(10) == 1 and "in use" in "".join(second_lines), "a second copy refuses to start")
            before = send("GET", "/api/events")
            check(server.poll() is None, "the server is still running")
            server.kill()
            server.wait()
            server, _ = start_server(program, web_folder, folder)
            check(send("GET", "/api/events") == before, "players are still there after a restart")
        finally:
            server.kill()
            server.wait()
        if failures:
            print("Server output:", *lines[-15:], sep="\n")
    print("All server tests passed!" if failures == 0 else f"{failures} check(s) failed.")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
