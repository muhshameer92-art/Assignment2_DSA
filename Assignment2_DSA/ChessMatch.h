// ChessMatch header, one game of chess between two players: the clocks, the moves so far and how it ended.
// Every text about the game is made here from what really happened, so a UI only has to show it.
#pragma once
#include <random>
#include <string>
#include "vector.h"
#include "ChessBoard.h"
#include "ChessBot.h"
using namespace std;

struct timeControl {
	int minutes;//on each clock at the start
	int increment;//seconds added after every move
	static const int MAX_MINUTES = 60;
	static const int MAX_INCREMENT = 60;
	timeControl(int m = 5, int inc = 0) {
		minutes = m;
		increment = inc;
	}
	bool isValid() const {
		return minutes >= 1 && minutes <= MAX_MINUTES && increment >= 0 && increment <= MAX_INCREMENT;
	}
	string getName() const {
		return to_string(minutes) + "+" + to_string(increment);
	}
	//by the time one player gets for a game of 40 moves, the way chess sites do it
	string getCategory() const {
		int seconds = minutes * 60 + 40 * increment;
		if (seconds < 180)
			return "Bullet";
		if (seconds < 600)
			return "Blitz";
		return "Rapid";
	}
	static myVector<timeControl> presets() {
		const int choices[8][2] = { {1,0}, {2,1}, {3,0}, {3,2}, {5,0}, {10,0}, {10,5}, {15,10} };
		myVector<timeControl> list;
		for (int i = 0; i < 8; i++)
			list.push_back(timeControl(choices[i][0], choices[i][1]));
		return list;
	}
};
enum class gameEnding {
	unfinished,
	checkmate,
	timeout,
	stalemate,
	repetition,
	fiftyMoves,
	insufficientMaterial,
	timeoutAgainstKing//time ran out, but the other side has only a king and can't win
};
struct playedMove {
	string notation;//Nxf3+
	string phase;//Opening, Development, Middlegame or Endgame
	chessMove move;
	chessMove rook;//the rook's part of castling, from and to are equal otherwise
	int captureSquare;//-1 if nothing was taken
	int spent;//milliseconds
	int clocks[2];//White and Black after the move, in milliseconds
	int checkedKing;//square of the king that is now in check, -1 if none
	string squares;//the 64 squares after the move
	playedMove() {
		captureSquare = checkedKing = -1;
		spent = clocks[0] = clocks[1] = 0;
	}
};
//everything about a finished game
struct chessGame {
	timeControl control;
	string opening;
	string startSquares;
	myVector<playedMove> moves;
	gameEnding ending;
	int winner;//0 White, 1 Black, -1 for a draw
	int clocks[2];//when the game ended
	string title;//Checkmate
	string explanation;//why the game ended
	string highlight;
	int highlightMove;//index in moves
	chessGame() {
		ending = gameEnding::unfinished;
		winner = highlightMove = -1;
		clocks[0] = clocks[1] = 0;
	}
	//time used by both players together, in milliseconds
	int duration() const {
		int start = control.minutes * 60000;
		int total = 2 * start - clocks[0] - clocks[1];
		return total + moves.size() * control.increment * 1000;
	}
};

class chessMatch {
private:
	chessBoard board;
	chessGame game;
	string names[2];//White, Black
	myVector<string> positions;//key of every position so far, for the repetition rule

	string moveLabel(int index) const {
		return to_string(index / 2 + 1) + (index % 2 == 0 ? ". " : "... ") + game.moves.at(index).notation;
	}
	static string pieceName(char piece) {
		switch (toupper(piece)) {
		case 'P': return "pawn";
		case 'N': return "knight";
		case 'B': return "bishop";
		case 'R': return "rook";
		case 'Q': return "queen";
		}
		return "king";
	}
	static string countOf(int n, string word) {
		return to_string(n) + " " + word + (n == 1 ? "" : "s");
	}
	//points of material on the board for one side
	static int material(const string& squares, bool white) {
		int total = 0;
		for (int i = 0; i < (int)squares.length(); i++) {
			if (squares[i] != '.' && chessBoard::isWhite(squares[i]) == white)
				total += chessBot::pieceValue(squares[i]);
		}
		return total;
	}
	//how far one side is ahead after a number of moves
	int lead(int movesPlayed, bool white) const {
		const string squares = movesPlayed <= 0 ? game.startSquares : game.moves.at(movesPlayed - 1).squares;
		return material(squares, white) - material(squares, !white);
	}
	//the phases only go forward
	string choosePhase() const {
		int played = game.moves.size();
		string before = played == 0 ? "Opening" : game.moves.at(played - 1).phase;
		int pieces = 0, waiting = 0;//waiting: knights and bishops still on their first square
		const string start = "rnbqkbnr", now = board.getSquares();
		for (int i = 0; i < 64; i++) {
			if (toupper(now[i]) != 'P')
				pieces += chessBot::pieceValue(now[i]);
		}
		for (int i = 0; i < 8; i++) {
			if (start[i] != 'n' && start[i] != 'b')
				continue;
			waiting += now[i] == start[i] ? 1 : 0;
			waiting += now[56 + i] == (char)toupper(start[i]) ? 1 : 0;
		}
		if (before == "Endgame" || pieces <= 26)
			return "Endgame";
		if (before == "Middlegame" || (played >= 12 && waiting <= 2) || played >= 24)
			return "Middlegame";
		if (before == "Development" || played >= 6)
			return "Development";
		return "Opening";
	}
	void finish(gameEnding ending, int winner) {
		game.ending = ending;
		game.winner = winner;
		int mover = board.isWhiteToMove() ? 0 : 1;//the player who can't move, or whose time ran out
		string kings = chessBoard::squareName(board.getKingSquare(mover == 0));
		string count = countOf((game.moves.size() + 1) / 2, "move");
		switch (ending) {
		case gameEnding::checkmate:
			game.title = "Checkmate";
			game.explanation = names[winner] + " checkmated " + names[mover] + ". " + names[mover] + "'s king on " + kings
				+ " is in check and no legal move saves it.";
			break;
		case gameEnding::timeout:
			game.title = "Time ran out";
			game.explanation = names[mover] + " ran out of time after " + count + ", so " + names[winner] + " wins on the clock.";
			break;
		case gameEnding::timeoutAgainstKing:
			game.title = "Draw: time ran out";
			game.explanation = names[mover] + " ran out of time, but " + names[1 - mover]
				+ " has only a king left and could never give checkmate. The match is a draw.";
			break;
		case gameEnding::stalemate:
			game.title = "Stalemate";
			game.explanation = "It was " + names[mover] + "'s turn, but " + names[mover]
				+ " had no legal move and was not in check. That is stalemate, so the match is a draw.";
			break;
		case gameEnding::repetition:
			game.title = "Draw by repetition";
			game.explanation = "The same position came up for the third time with the same player to move, so the match is a draw.";
			break;
		case gameEnding::fiftyMoves:
			game.title = "Draw by the fifty-move rule";
			game.explanation = "Both players made fifty moves in a row without a capture or a pawn move, so the match is a draw.";
			break;
		case gameEnding::insufficientMaterial:
			game.title = "Draw: not enough pieces";
			game.explanation = "Neither player has enough pieces left to give checkmate, so the match is a draw.";
			break;
		case gameEnding::unfinished:
			break;
		}
		chooseHighlight();
	}
	// chooseHighlight finds the move that won the most material, O(n)
	void chooseHighlight() {
		int n = game.moves.size(), bestGain = 1;
		for (int i = 0; i < n; i++) {
			bool white = i % 2 == 0;
			if (game.winner != -1 && game.winner != i % 2)
				continue;//show the winner's move when there is one
			//compare with the position before the opponent's last move, else taking back would look like a win
			int before = lead(i, white), earlier = lead(i - 1, white);
			int after = lead(i + 2 <= n ? i + 2 : n, white);//after the opponent's answer
			int gain = after - (before > earlier ? before : earlier);
			if (gain > bestGain) {
				bestGain = gain;
				game.highlightMove = i;
			}
		}
		if (game.highlightMove != -1) {
			playedMove best = game.moves.at(game.highlightMove);
			string what;
			if (best.captureSquare != -1) {
				const string before = game.highlightMove == 0 ? game.startSquares : game.moves.at(game.highlightMove - 1).squares;
				what = " took a " + pieceName(before[best.captureSquare]);
			}
			if (best.move.promotion)
				what += (what == "" ? "" : " and") + string(" promoted a pawn to a ") + pieceName(best.move.promotion);
			game.highlight = moveLabel(game.highlightMove) + ": " + names[game.highlightMove % 2] + what
				+ " and came out " + countOf(bestGain, "point") + " of material better.";
			return;
		}
		for (int i = 0; i < n; i++) {
			if (game.highlightMove == -1 || game.moves.at(i).spent > game.moves.at(game.highlightMove).spent)
				game.highlightMove = i;
		}
		if (game.highlightMove != -1)
			game.highlight = moveLabel(game.highlightMove) + ": " + names[game.highlightMove % 2] + " thought about this move for "
				+ countOf(game.moves.at(game.highlightMove).spent / 1000, "second") + ", the longest of the match.";
	}
	void checkEnding() {
		int repeats = 0;
		for (int i = 0; i < positions.size(); i++)
			repeats += positions.at(i) == positions.at(positions.size() - 1) ? 1 : 0;
		if (!board.hasLegalMove()) {
			if (board.isInCheck(board.isWhiteToMove()))
				finish(gameEnding::checkmate, board.isWhiteToMove() ? 1 : 0);
			else
				finish(gameEnding::stalemate, -1);
		}
		else if (board.cannotBeWon())
			finish(gameEnding::insufficientMaterial, -1);
		else if (repeats >= 3)
			finish(gameEnding::repetition, -1);
		else if (board.getQuietHalfMoves() >= 100)
			finish(gameEnding::fiftyMoves, -1);
	}
public:
	// a FEN text starts the game from another position, which the tests use
	chessMatch(string white, string black, timeControl control, string fen = "") {
		if (fen != "")
			board.setPosition(fen);
		names[0] = white;
		names[1] = black;
		game.control = control;
		game.clocks[0] = game.clocks[1] = control.minutes * 60000;
		game.startSquares = board.getSquares();
		positions.push_back(board.positionKey());
	}
	bool isOver() const {
		return game.ending != gameEnding::unfinished;
	}
	const chessGame& getGame() const {
		return game;
	}
	const chessBoard& getBoard() const {
		return board;
	}
	// playMove makes a legal move that took some milliseconds
	// if the clock ran out first, the move doesn't count and the game ends
	void playMove(const chessMove& move, int spent) {
		if (isOver())
			return;
		int mover = board.isWhiteToMove() ? 0 : 1;
		if (spent >= game.clocks[mover]) {
			game.clocks[mover] = 0;
			if (board.hasOnlyKing(mover == 1))
				finish(gameEnding::timeoutAgainstKing, -1);
			else
				finish(gameEnding::timeout, 1 - mover);
			return;
		}
		game.clocks[mover] += game.control.increment * 1000 - spent;
		playedMove played;
		played.notation = board.notation(move);
		played.move = move;
		if (board.isCastling(move))
			played.rook = chessBoard::castlingRook(move);
		played.captureSquare = board.captureSquare(move);
		played.spent = spent;
		played.clocks[0] = game.clocks[0];
		played.clocks[1] = game.clocks[1];
		board.play(move);
		played.phase = choosePhase();
		played.squares = board.getSquares();
		if (board.isInCheck(board.isWhiteToMove()))
			played.checkedKing = board.getKingSquare(board.isWhiteToMove());
		game.moves.push_back(played);
		positions.push_back(board.positionKey());
		checkEnding();
	}
	// playToTheEnd lets the bot move for both players until the game is over
	void playToTheEnd(mt19937& random) {
		chessBot bot(random);
		chessOpening opening = bot.chooseOpening();
		game.opening = opening.name;
		size_t next = 0;
		while (!isOver()) {
			int mover = board.isWhiteToMove() ? 0 : 1;
			chessMove move;
			bool known = next < opening.moves.length();
			if (known) {
				size_t end = opening.moves.find(' ', next);
				if (end == string::npos)
					end = opening.moves.length();
				known = chessBot::findMove(board, opening.moves.substr(next, end - next), move);
				next = end + 1;
			}
			if (!known)
				move = bot.chooseMove(board, positions);
			playMove(move, bot.chooseTime(game.clocks[mover], game.control.minutes * 60000, game.control.increment * 1000, known));
		}
	}
};
