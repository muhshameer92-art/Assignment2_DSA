// Web server for the chess club. It serves the page in web/ and answers its
// requests (listed in web/API.md) by calling clubManager.
//
// Usage: ChessServer [port] [web folder]      defaults: 8080, and web/ is searched for

// The libraries come first because they need the standard library's own headers.
#include "third_party/httplib.h"
#include "third_party/json.hpp"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>

#include "../Assignment2_DSA/ClubManager.h"

using json = nlohmann::ordered_json; // keeps the fields in the order written below
using httplib::Request;
using httplib::Response;

// The server answers each request on its own thread, but clubManager is not
// built for that. Every route holds this lock while it uses the manager AND
// while it copies players into JSON, since another request could delete them.
std::mutex clubLock;

// ---------- Building replies ----------

void sendJson(Response& res, int status, const json& body) {
    res.status = status;
    // "replace" stops a badly encoded name from throwing an exception
    res.set_content(body.dump(-1, ' ', false, json::error_handler_t::replace), "application/json");
}

void sendError(Response& res, int status, const std::string& code, const std::string& message) {
    json body;
    body["error"]["code"] = code;
    body["error"]["message"] = message;
    sendJson(res, status, body);
}

json playerToJson(const person& p) {
    json j;
    j["id"] = p.getPlayerID();
    j["username"] = p.getUsername();
    j["score"] = p.getScore();
    j["level"] = p.getLvl();
    j["matchesPlayed"] = p.getMatchesplayed();
    j["wins"] = p.getWins();
    j["losses"] = p.getLosses();
    j["draws"] = p.getDraws();
    return j;
}

void sendList(Response& res, const playerListResult& list) {
    json body;
    body["players"] = json::array(); // stays [] when there are no players
    for (int i = 0; i < list.players.size(); i++)
        body["players"].push_back(playerToJson(list.players.at(i)));
    sendJson(res, 200, body);
}

json timeControlToJson(const timeControl& control) {
    json j;
    j["minutes"] = control.minutes;
    j["increment"] = control.increment;
    j["name"] = control.getName();
    j["category"] = control.getCategory();
    return j;
}

std::string endingCode(gameEnding ending) {
    switch (ending) {
    case gameEnding::checkmate: return "checkmate";
    case gameEnding::timeout: return "timeout";
    case gameEnding::stalemate: return "stalemate";
    case gameEnding::repetition: return "repetition";
    case gameEnding::fiftyMoves: return "fifty_moves";
    case gameEnding::insufficientMaterial: return "insufficient_material";
    case gameEnding::timeoutAgainstKing: return "timeout_draw";
    default: return "unfinished";
    }
}

// The whole game, so the page can show it without knowing any rules of chess
json gameToJson(const chessGame& game) {
    json j;
    j["timeControl"] = timeControlToJson(game.control);
    j["opening"] = game.opening;
    j["ending"] = endingCode(game.ending);
    j["title"] = game.title;
    j["explanation"] = game.explanation;
    j["highlight"]["move"] = game.highlightMove;
    j["highlight"]["text"] = game.highlight;
    j["durationMs"] = game.duration();
    j["clocks"] = { game.clocks[0], game.clocks[1] };
    j["start"] = game.startSquares;
    j["moves"] = json::array();
    for (int i = 0; i < game.moves.size(); i++) {
        playedMove played = game.moves.at(i);
        json m;
        m["san"] = played.notation;
        m["phase"] = played.phase;
        m["from"] = played.move.from;
        m["to"] = played.move.to;
        if (played.rook.from != played.rook.to)
            m["rook"] = { { "from", played.rook.from }, { "to", played.rook.to } };
        if (played.captureSquare != -1)
            m["captured"] = played.captureSquare;
        if (played.checkedKing != -1)
            m["check"] = played.checkedKing;
        m["spentMs"] = played.spent;
        m["clocks"] = { played.clocks[0], played.clocks[1] };
        m["squares"] = played.squares;
        j["moves"].push_back(m);
    }
    return j;
}

// Turns a failed clubManager result into the matching error reply
void sendFailure(Response& res, const clubResult& result) {
    switch (result.status) {
    case clubStatus::notFound:
        return sendError(res, 404, "not_found", result.message);
    case clubStatus::usernameTaken:
        return sendError(res, 409, "username_taken", result.message);
    case clubStatus::clubFull:
        return sendError(res, 409, "club_full", result.message);
    case clubStatus::samePlayer:
        return sendError(res, 400, "same_player", result.message);
    case clubStatus::invalidCount:
        return sendError(res, 400, "invalid_k", result.message);
    case clubStatus::invalidRange:
        return sendError(res, 400, "invalid_range", result.message);
    case clubStatus::invalidTime:
        return sendError(res, 400, "invalid_time", result.message);
    case clubStatus::emptyName:
    case clubStatus::invalidName:
        return sendError(res, 400, "invalid_username", result.message);
    default:
        return sendError(res, 500, "server_error", result.message);
    }
}

// ---------- Reading requests ----------

// clubManager decides which names are fine. These few are refused as well because
// the page puts the name in an address: browsers read . and .. as folder steps,
// and an address has a limited length.
bool fitsInAddress(const std::string& name) {
    size_t first = name.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return true; // empty, which clubManager reports
    std::string trimmed = name.substr(first, name.find_last_not_of(" \t\r\n") - first + 1);
    return trimmed != "." && trimmed != ".." && trimmed.length() <= 100;
}

// Splits an address such as /api/players/ALI%20KHAN/nearby?k=3 into the username
// and what follows it. This uses the address as it was sent, because req.path is
// already decoded and a / inside a name would look like the end of the name.
void readPlayerPath(const Request& req, std::string& username, std::string& rest) {
    std::string path = req.target.substr(0, req.target.find('?'));
    path = path.substr(std::string("/api/players/").length());
    size_t slash = path.find('/');
    username = httplib::decode_path_component(path.substr(0, slash));
    rest = slash == std::string::npos ? "" : path.substr(slash);
}

// Reads ?k= as a whole number above 0. Sends the error itself and returns false if it isn't one.
bool readK(const Request& req, Response& res, int& k) {
    std::string text = req.get_param_value("k");
    bool valid = !text.empty() && text.length() <= 9; // 9 digits always fit in an int
    for (char c : text)
        valid = valid && c >= '0' && c <= '9';
    k = valid ? std::stoi(text) : 0;
    if (k > 0)
        return true;
    sendError(res, 400, "invalid_k", "k must be a whole number greater than 0!");
    return false;
}

// Reads ?order=, which must be one of the two words (the first one when it is left out)
bool readOrder(const Request& req, Response& res, const std::string& first, const std::string& second, std::string& order) {
    order = req.has_param("order") ? req.get_param_value("order") : first;
    if (order == first || order == second)
        return true;
    sendError(res, 400, "invalid_order", "order must be " + first + " or " + second + "!");
    return false;
}

// Reads the JSON object a POST request carries
bool readBody(const Request& req, Response& res, json& body) {
    // Other websites can only send plain text or form data here without the
    // browser asking first, so insisting on JSON keeps them out.
    std::string type = req.get_header_value("Content-Type");
    if (type.substr(0, type.find(';')) != "application/json") {
        sendError(res, 415, "unsupported_type", "Send the data as application/json!");
        return false;
    }
    body = json::parse(req.body, nullptr, false); // false: no exception on bad input
    if (!body.is_object()) {
        sendError(res, 400, "invalid_json", "The request is not a JSON object!");
        return false;
    }
    return true;
}

// Reads one text field out of that object
bool readText(const json& body, Response& res, const std::string& field, std::string& value) {
    if (!body.contains(field) || !body[field].is_string()) {
        sendError(res, 400, "invalid_json", "\"" + field + "\" must be given as text!");
        return false;
    }
    value = body[field].get<std::string>();
    return true;
}

// Reads the optional "timeControl" of a match. clubManager checks whether the numbers make sense.
bool readTimeControl(const json& body, Response& res, timeControl& control) {
    if (!body.contains("timeControl"))
        return true; // keeps the usual one
    const json& given = body["timeControl"];
    int* targets[] = { &control.minutes, &control.increment };
    const char* fields[] = { "minutes", "increment" };
    for (int i = 0; i < 2; i++) {
        bool isNumber = given.is_object() && given.contains(fields[i]) && given[fields[i]].is_number_integer();
        long long number = isNumber ? given[fields[i]].get<long long>() : 0;
        // the limits only keep the number inside an int
        if (!isNumber || number < -1000 || number > 1000) {
            sendError(res, 400, "invalid_time", "The time control needs whole numbers for minutes and increment!");
            return false;
        }
        *targets[i] = (int)number;
    }
    return true;
}

// ---------- Routes ----------

void addRoutes(httplib::Server& server, clubManager& club) {
    // Register
    server.Post("/api/players", [&club](const Request& req, Response& res) {
        json body;
        std::string username;
        if (!readBody(req, res, body) || !readText(body, res, "username", username))
            return;
        if (!fitsInAddress(username))
            return sendError(res, 400, "invalid_username",
                             "Username can't be . or .. or longer than 100 characters!");
        std::lock_guard<std::mutex> guard(clubLock);
        playerResult result = club.registerPlayer(username, 0, 0, 0, 0);
        if (!result.success())
            return sendFailure(res, result);
        std::cout << result.player.getUsername() << ": " << result.message << std::endl;
        sendJson(res, 201, playerToJson(result.player));
    });

    // Directory A to Z, or only the names between from and to
    server.Get("/api/players", [&club](const Request& req, Response& res) {
        bool hasFrom = req.has_param("from"), hasTo = req.has_param("to");
        std::string from = req.get_param_value("from"), to = req.get_param_value("to");
        if ((hasFrom || hasTo) && (from.empty() || to.empty()))
            return sendError(res, 400, "invalid_range", "Give both ends of the range!");
        std::lock_guard<std::mutex> guard(clubLock);
        playerListResult result = hasFrom ? club.getDirectoryRange(from, to) : club.getDirectory();
        if (!result.success())
            return sendFailure(res, result);
        sendList(res, result);
    });

    // Find one player (hash table), or with /nearby after the name, their nearest opponents
    server.Get("/api/players/(.+)", [&club](const Request& req, Response& res) {
        std::string username, rest;
        readPlayerPath(req, username, rest);
        if (rest == "") {
            std::lock_guard<std::mutex> guard(clubLock);
            playerResult result = club.findPlayerByHash(username);
            if (!result.success())
                return sendFailure(res, result);
            sendJson(res, 200, playerToJson(result.player));
        }
        else if (rest == "/nearby") {
            int k;
            if (!readK(req, res, k))
                return;
            std::lock_guard<std::mutex> guard(clubLock);
            playerListResult result = club.getNearbyPlayers(username, k);
            if (!result.success())
                return sendFailure(res, result);
            sendList(res, result);
        }
        else
            res.status = 404; // the error handler in main() writes the reply
    });

    // Remove
    server.Delete("/api/players/(.+)", [&club](const Request& req, Response& res) {
        std::string username, rest;
        readPlayerPath(req, username, rest);
        if (rest != "") {
            res.status = 404;
            return;
        }
        std::lock_guard<std::mutex> guard(clubLock);
        playerResult result = club.removePlayer(username);
        if (!result.success())
            return sendFailure(res, result);
        std::cout << result.player.getUsername() << ": " << result.message << std::endl;
        sendJson(res, 200, playerToJson(result.player));
    });

    // The time controls to choose from
    server.Get("/api/time-controls", [](const Request&, Response& res) {
        json body;
        body["presets"] = json::array();
        myVector<timeControl> presets = timeControl::presets();
        for (int i = 0; i < presets.size(); i++)
            body["presets"].push_back(timeControlToJson(presets.at(i)));
        body["maxMinutes"] = +timeControl::MAX_MINUTES;
        body["maxIncrement"] = +timeControl::MAX_INCREMENT;
        sendJson(res, 200, body);
    });

    // Match: player1 is White. The whole game is played here and the reply holds every move.
    server.Post("/api/matches", [&club](const Request& req, Response& res) {
        json body;
        std::string player1, player2;
        timeControl control;
        if (!readBody(req, res, body) || !readText(body, res, "player1", player1) ||
            !readText(body, res, "player2", player2) || !readTimeControl(body, res, control))
            return;
        std::lock_guard<std::mutex> guard(clubLock);
        matchResult match = club.conductMatch(player1, player2, control);
        if (!match.success())
            return sendFailure(res, match);
        std::cout << match.message << " " << match.game.explanation << std::endl;
        json reply;
        if (match.isDraw)
            reply["result"] = "draw";
        else
            reply["result"] = match.winner == match.player1.getUsername() ? "player1" : "player2";
        reply["points"] = match.points;
        reply["player1"] = playerToJson(match.player1);
        reply["player2"] = playerToJson(match.player2);
        reply["game"] = gameToJson(match.game);
        sendJson(res, 200, reply);
    });

    // Leaderboard, from the AVL tree
    server.Get("/api/leaderboard", [&club](const Request& req, Response& res) {
        std::string order;
        if (!readOrder(req, res, "desc", "asc", order))
            return;
        std::lock_guard<std::mutex> guard(clubLock);
        sendList(res, order == "asc" ? club.getLeaderBoard() : club.getLeaderBoardDescending());
    });

    // Top K, from the max heap
    server.Get("/api/leaderboard/top", [&club](const Request& req, Response& res) {
        int k;
        if (!readK(req, res, k))
            return;
        std::lock_guard<std::mutex> guard(clubLock);
        sendList(res, club.getTopK(k));
    });

    // Recent events, from the notice board
    server.Get("/api/events", [&club](const Request& req, Response& res) {
        std::string order;
        if (!readOrder(req, res, "newest", "oldest", order))
            return;
        std::lock_guard<std::mutex> guard(clubLock);
        sendList(res, order == "oldest" ? club.getRecentEventsBackward() : club.getRecentEvents());
    });
}

// ---------- Starting up ----------

// Visual Studio and g++ start programs in different folders, so look in a few places
std::string findWebFolder() {
    for (std::string folder : { "web", "../web", "../../web" }) {
        if (std::filesystem::exists(folder + "/index.html"))
            return folder;
    }
    return "";
}

int main(int argc, char* argv[]) {
    int port = argc > 1 ? std::atoi(argv[1]) : 8080;
    if (port < 1 || port > 65535) {
        std::cout << "Usage: ChessServer [port] [web folder]" << std::endl;
        return 1;
    }
    std::string webFolder = argc > 2 ? argv[2] : findWebFolder();
    std::string address = "127.0.0.1:" + std::to_string(port);
    std::string localhost = "localhost:" + std::to_string(port);

    clubManager club;
    httplib::Server server;

    // The library's default lets a second copy start on the same port, and
    // two copies would overwrite each other's saved data.
    server.set_socket_options([](socket_t sock) {
#ifdef _WIN32
        httplib::set_socket_opt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
#else
        httplib::set_socket_opt(sock, SOL_SOCKET, SO_REUSEADDR, 1);
#endif
    });
    // 127.0.0.1 means only this computer can connect
    if (!server.bind_to_port("127.0.0.1", port)) {
        std::cout << "Port " << port << " is in use. Is the server already running?" << std::endl;
        return 1;
    }

    // Refuse requests that reached this address under another website's name
    server.set_pre_routing_handler([=](const Request& req, Response& res) {
        std::string host = req.get_header_value("Host");
        if (host == address || host == localhost)
            return httplib::Server::HandlerResponse::Unhandled;
        sendError(res, 403, "forbidden", "Open the page at http://" + address);
        return httplib::Server::HandlerResponse::Handled;
    });
    // Anything that ended in an error without a reply of its own, such as an unknown address
    server.set_error_handler([](const Request& req, Response& res) {
        if (!res.body.empty() || req.path.rfind("/api/", 0) != 0)
            return;
        if (res.status == 404)
            sendError(res, 404, "unknown_route", "The server has no such address!");
        else
            sendError(res, res.status, "bad_request", "The server could not read the request!");
    });
    server.set_exception_handler([](const Request&, Response& res, std::exception_ptr) {
        sendError(res, 500, "server_error", "Something went wrong in the server!");
    });
    server.set_payload_max_length(64 * 1024); // requests here are tiny

    addRoutes(server, club);

    if (webFolder.empty())
        std::cout << "No web/index.html found, so only the /api addresses will work." << std::endl;
    // no-cache makes the browser pick up edits to the page on every refresh
    else if (!server.set_mount_point("/", webFolder, { { "Cache-Control", "no-cache" } })) {
        std::cout << "Can't open the web folder: " << webFolder << std::endl;
        return 1;
    }

    // Opened after the port is taken, so a second copy never touches the file
    std::cout << club.openClub("club_data.txt").message << std::endl;
    std::cout << "Club data file: " << std::filesystem::absolute("club_data.txt").string() << std::endl;
    std::cout << "Open http://" << address << " in your browser. Press Ctrl+C to stop." << std::endl;
    server.listen_after_bind();
    return 0;
}
