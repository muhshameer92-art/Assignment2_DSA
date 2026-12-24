//Tests for the chess rules, the clocks and the endings
//Run from the repository folder: g++ -std=c++20 -O2 tests/ChessTest.cpp -o ChessTest && ./ChessTest
#include <iostream>
#include "../Assignment2_DSA/ChessMatch.h"
using namespace std;

int failures = 0;

void check(bool passed, string what) {
	if (!passed) {
		cout << "FAILED: " << what << endl;
		failures++;
	}
}
//counts every line of play up to a depth, the usual way to compare a move generator with known totals
long long countLines(const chessBoard& board, int depth) {
	chessMoveList list;
	board.legalMoves(list);
	if (depth == 1)
		return list.count;
	long long total = 0;
	for (int i = 0; i < list.count; i++) {
		chessBoard next = board;
		next.play(list.moves[i]);
		total += countLines(next, depth - 1);
	}
	return total;
}
void testMoveCounts() {
	//positions and totals from https://www.chessprogramming.org/Perft_Results
	struct known { string fen; int depth; long long lines; };
	known positions[] = {
		{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 4, 197281 },
		{ "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862 },
		{ "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624 },
		{ "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333 },
		{ "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379 },
		{ "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 3, 89890 },
	};
	for (const known& p : positions) {
		chessBoard board;
		board.setPosition(p.fen);
		long long lines = countLines(board, p.depth);
		check(lines == p.lines, p.fen + " has " + to_string(p.lines) + " lines, got " + to_string(lines));
	}
}
//plays moves written as text, each taking one second
chessMatch playText(string moves, string fen = "", timeControl control = timeControl(5, 0)) {
	chessMatch match("ALI", "SARA", control, fen);
	size_t start = 0;
	while (start < moves.length()) {
		size_t end = moves.find(' ', start);
		if (end == string::npos)
			end = moves.length();
		string text = moves.substr(start, end - start);
		chessMove move;
		bool found = chessBot::findMove(match.getBoard(), text, move);
		check(found && !match.isOver(), text + " can be played in " + moves);
		if (!found)
			break;
		match.playMove(move, 1000);
		start = end + 1;
	}
	return match;
}
void checkEnding(const chessMatch& match, gameEnding ending, int winner, string what) {
	check(match.getGame().ending == ending && match.getGame().winner == winner, what);
}
void testNotation() {
	struct example { string fen; string moves[4]; };
	example examples[] = {
		{ "4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", { "O-O", "O-O-O", "Rxh8", "" } },
		{ "3k4/8/8/8/R7/8/4K3/R7 w - - 0 1", { "R1a3", "R4a3", "Rd1+", "Rd4+" } },//same column
		{ "3k4/8/8/8/8/8/4K3/R6R w - - 0 1", { "Rad1+", "Rhd1+", "Ra8+", "Rab1" } },//same row
		{ "8/k7/8/3pP3/8/8/8/K7 w - d6 0 1", { "exd6", "e6", "Kb1", "Kb2" } },//en passant
		{ "1n5k/P7/8/8/8/8/8/K7 w - - 0 1", { "axb8=Q+", "axb8=N", "a8=R", "a8=B" } },
		{ "7k/8/8/8/Q6Q/8/8/K6Q w - - 0 1", { "Q4d4+", "Qad1", "Q1e4", "Qe8+" } },
	};
	for (const example& e : examples) {
		chessBoard board;
		board.setPosition(e.fen);
		for (const string& text : e.moves) {
			chessMove move;
			bool expected = text != "" && text != "Rxh8" && text != "Q4d4+";//these two don't exist
			check(chessBot::findMove(board, text, move) == expected, "\"" + text + "\" in " + e.fen);
		}
	}
}
void testEndings() {
	chessMatch mate = playText("f3 e5 g4 Qh4");
	checkEnding(mate, gameEnding::checkmate, 1, "fool's mate is won by Black");
	check(mate.getGame().moves.at(3).notation == "Qh4#", "checkmate is written with #");
	check(mate.getGame().explanation.find("SARA checkmated ALI. ALI's king on e1") == 0, "checkmate text: " + mate.getGame().explanation);
	chessMatch stale = playText("e3 a5 Qh5 Ra6 Qxa5 h5 h4 Rah6 Qxc7 f6 Qxd7 Kf7 Qxb7 Qd3 Qxb8 Qh7 Qxc8 Kg6 Qe6");
	checkEnding(stale, gameEnding::stalemate, -1, "shortest known stalemate");
	check(stale.getGame().explanation.find("It was SARA's turn") == 0, "stalemate text: " + stale.getGame().explanation);
	checkEnding(playText("Nf3 Nf6 Ng1 Ng8 Nf3 Nf6 Ng1 Ng8"), gameEnding::repetition, -1, "third time the same position");
	checkEnding(playText("Nf3 Nf6 Ng1 Ng8 Nf3 Nf6 Ng1"), gameEnding::unfinished, -1, "twice is not enough");
	checkEnding(playText("Kd2", "7k/8/8/8/8/8/8/R3K3 w - - 99 80"), gameEnding::fiftyMoves, -1, "fifty-move rule");
	checkEnding(playText("Ra8", "7k/8/6K1/8/8/8/8/R7 w - - 99 80"), gameEnding::checkmate, 0, "checkmate comes before the fifty-move rule");
	checkEnding(playText("Kxd2", "7k/8/8/8/8/8/3r4/4K1N1 w - - 0 1"), gameEnding::insufficientMaterial, -1, "a lone knight can't win");
	checkEnding(playText("Kxd2", "7k/8/8/8/8/8/3r4/4K1NN w - - 0 1"), gameEnding::unfinished, -1, "two knights still count");
}
void testClocks() {
	chessMatch match("ALI", "SARA", timeControl(1, 2));
	chessMove move;
	chessBot::findMove(match.getBoard(), "e4", move);
	match.playMove(move, 10000);
	check(match.getGame().clocks[0] == 52000 && match.getGame().clocks[1] == 60000, "10 s used, 2 s added");
	chessBot::findMove(match.getBoard(), "e5", move);
	match.playMove(move, 60000);
	checkEnding(match, gameEnding::timeout, 0, "Black used the whole minute");
	check(match.getGame().moves.size() == 1 && match.getGame().clocks[1] == 0, "the late move is not played");
	check(match.getGame().explanation == "SARA ran out of time after 1 move, so ALI wins on the clock.", match.getGame().explanation);
	check(match.getGame().duration() == 70000, "duration is the time both used");
	match.playMove(move, 1);
	check(match.getGame().moves.size() == 1, "no move after the end");

	chessMatch lone("ALI", "SARA", timeControl(1, 0), "7k/8/8/8/8/8/8/R3K3 w - - 0 1");
	chessBot::findMove(lone.getBoard(), "Kd2", move);
	lone.playMove(move, 60000);
	checkEnding(lone, gameEnding::timeoutAgainstKing, -1, "a lone king can't win on time");
}
void testHighlight() {
	chessGame game = playText("e4 d5 exd5 Qxd5 Nc3 Qd4 Nf3 Qe5 Nxe5 a6").getGame();
	check(game.highlightMove == -1, "no highlight before the end");
	game = playText("e4 e5 Qh5 Nc6 Bc4 Nf6 Qxf7").getGame();
	check(game.title == "Checkmate" && game.highlightMove >= 0 && game.highlight != "", "a highlight without a big capture: " + game.highlight);
	game = playText("Rxh8", "k6q/8/1K6/8/8/8/8/7R w - - 0 1").getGame();
	check(game.highlight == "1. Rxh8#: ALI took a queen and came out 9 points of material better.", game.highlight);
	//White takes a rook back after losing one, which wins nothing
	game = playText("Kh2 Rxa1 Rxa1 Kf8 Kh3 Kg8 Ra8", "r5k1/5ppp/8/8/8/8/8/R3R2K w - - 0 1").getGame();
	check(game.highlight.find("took") == string::npos, "an even trade is no highlight: " + game.highlight);
}
void testTimeControls() {
	string expected = "Bullet Bullet Blitz Blitz Blitz Rapid Rapid Rapid ", got;
	for (int i = 0; i < timeControl::presets().size(); i++)
		got += timeControl::presets().at(i).getCategory() + " ";
	check(got == expected, "categories: " + got);
	check(!timeControl(0, 5).isValid() && !timeControl(61, 0).isValid() && !timeControl(5, -1).isValid(), "limits");
}
void testOpenings() {
	for (int i = 0; i < chessBot::openings().size(); i++)
		playText(chessBot::openings().at(i).moves);
}
//replays whole games written by the bot and checks them against the rules once more
void testWholeGames() {
	mt19937 random(7);
	for (int g = 0; g < 40; g++) {
		timeControl control = timeControl::presets().at(g % 8);
		chessMatch match("ALI", "SARA", control);
		match.playToTheEnd(random);
		const chessGame& game = match.getGame();
		chessBoard board;
		int clocks[2] = { control.minutes * 60000, control.minutes * 60000 };
		for (int i = 0; i < game.moves.size(); i++) {
			playedMove played = game.moves.at(i);
			chessMove found;
			check(chessBot::findMove(board, played.notation, found) && found == played.move, "legal and well written: " + played.notation);
			board.play(found);
			check(board.getSquares() == played.squares, "position after " + played.notation);
			clocks[i % 2] += control.increment * 1000 - played.spent;
			check(clocks[0] == played.clocks[0] && clocks[1] == played.clocks[1] && clocks[i % 2] > 0, "clocks after " + played.notation);
		}
		bool mate = game.moves.at(game.moves.size() - 1).notation.back() == '#';
		check(mate == (game.ending == gameEnding::checkmate), "checkmate matches the last move");
		check((game.winner == -1) == (game.ending != gameEnding::checkmate && game.ending != gameEnding::timeout), "winner matches the ending");
		if (game.ending == gameEnding::timeout)
			check(game.clocks[1 - game.winner] == 0 && game.clocks[game.winner] > 0, "the loser's clock is at zero");
		check(game.explanation != "" && game.highlight != "", "texts");
	}
}
int main() {
	testMoveCounts();
	testNotation();
	testEndings();
	testClocks();
	testHighlight();
	testTimeControls();
	testOpenings();
	testWholeGames();
	cout << (failures == 0 ? "All chess tests passed!" : to_string(failures) + " check(s) failed.") << endl;
	return failures == 0 ? 0 : 1;
}
