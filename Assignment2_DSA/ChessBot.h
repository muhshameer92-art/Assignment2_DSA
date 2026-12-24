// ChessBot header, chooses the moves of the club's players during a match.
// It looks a few moves ahead, and now and then settles for less than the best move, as people do.
#pragma once
#include <random>
#include <string>
#include "vector.h"
#include "ChessBoard.h"
using namespace std;

//well known first moves, so that a match starts the way real ones do
struct chessOpening {
	string name;
	string moves;
};

class chessBot {
private:
	static const int MATE = 100000;
	mt19937& random;//not rand(), which starts over in every thread of the web server on Windows

	int randomBetween(int low, int high) {
		return low + (int)(random() % (unsigned)(high - low + 1));
	}
	static int distance(int a, int b) {
		return a > b ? a - b : b - a;
	}
	//0 at the edge of the board, 3 in the middle
	static int centrality(int square) {
		int row = square / 8, column = square % 8;
		int fromRow = row < 4 ? row : 7 - row;
		int fromColumn = column < 4 ? column : 7 - column;
		return fromRow < fromColumn ? fromRow : fromColumn;
	}
	// evaluate scores the position in hundredths of a pawn, positive is good for the side to move, O(1)
	static int evaluate(const chessBoard& board) {
		int score = 0;//from White's side
		int pieces[2] = { 0, 0 };//value of everything except pawns and kings, White then Black
		int pawns[2] = { 0, 0 };
		for (int i = 0; i < 64; i++) {
			char piece = board.at(i);
			if (piece == '.')
				continue;
			int side = chessBoard::isWhite(piece) ? 0 : 1;
			if (toupper(piece) == 'P')
				pawns[side]++;
			else
				pieces[side] += 100 * pieceValue(piece);
		}
		bool endgame = pieces[0] + pieces[1] <= 2600;
		for (int i = 0; i < 64; i++) {
			char piece = board.at(i);
			if (piece == '.')
				continue;
			bool white = chessBoard::isWhite(piece);
			int advanced = white ? 7 - i / 8 : i / 8;//rows away from the own side
			int column = i % 8;
			int worth = 100 * pieceValue(piece);
			switch (toupper(piece)) {
			case 'P':
				worth += (advanced - 1) * (endgame ? 14 : 4) + (column == 3 || column == 4 ? 6 * (advanced - 1) : 0);
				break;
			case 'N':
				worth += 14 * centrality(i) + 10;
				break;
			case 'B':
				worth += 8 * centrality(i) + (advanced > 0 ? 10 : 0) + 20;
				break;
			case 'R':
				worth += advanced == 6 ? 20 : 0;
				break;
			case 'Q':
				worth += 4 * centrality(i);
				break;
			case 'K':
				if (endgame)
					worth += 12 * centrality(i);
				else//stay behind the pawns, near a corner
					worth += -30 * advanced + (column <= 2 || column >= 6 ? 30 : 0);
				break;
			}
			score += white ? worth : -worth;
		}
		//far ahead and the other side has no pawns left: drive its king to the edge, own king close by
		for (int side = 0; side < 2; side++) {
			int other = 1 - side;
			if (pawns[other] == 0 && pieces[side] >= pieces[other] + 400) {
				int own = board.getKingSquare(side == 0), hunted = board.getKingSquare(side == 1);
				int edge = 40 * (3 - centrality(hunted));
				int close = 6 * (14 - distance(own / 8, hunted / 8) - distance(own % 8, hunted % 8));
				score += side == 0 ? edge + close : -(edge + close);
			}
		}
		return board.isWhiteToMove() ? score : -score;
	}
	//good captures first, which lets the search below skip more of the rest
	static void sortCaptures(const chessBoard& board, chessMoveList& list) {
		int worth[256];
		for (int i = 0; i < list.count; i++) {
			const chessMove& move = list.moves[i];
			char taken = board.at(move.to);
			worth[i] = (taken == '.' ? 0 : 10 * pieceValue(taken) + 10 - pieceValue(board.at(move.from))) + (move.promotion == 'Q' ? 90 : 0);
		}
		int front = 0;//insertion sort of the captures only
		for (int i = 0; i < list.count; i++) {
			if (worth[i] <= 0)
				continue;
			chessMove move = list.moves[i];
			int value = worth[i];
			list.moves[i] = list.moves[front];
			worth[i] = worth[front];
			int j = front++;
			for (; j > 0 && worth[j - 1] < value; j--) {
				list.moves[j] = list.moves[j - 1];
				worth[j] = worth[j - 1];
			}
			list.moves[j] = move;
			worth[j] = value;
		}
	}
	// settle plays out the captures, so that a position is not judged in the middle of an exchange
	static int settle(const chessBoard& board, int alpha, int beta) {
		int best = evaluate(board);
		if (best >= beta)
			return best;
		if (best > alpha)
			alpha = best;
		chessMoveList list;
		board.possibleMoves(list, true);
		sortCaptures(board, list);
		for (int i = 0; i < list.count; i++) {
			chessBoard next = board;
			next.play(list.moves[i]);
			if (next.isInCheck(board.isWhiteToMove()))
				continue;
			int score = -settle(next, -beta, -alpha);
			if (score > best)
				best = score;
			if (score > alpha)
				alpha = score;
			if (alpha >= beta)
				break;
		}
		return best;
	}
	// search is minimax with alpha-beta pruning
	static int search(const chessBoard& board, int depth, int alpha, int beta, int played) {
		if (board.cannotBeWon())
			return 0;
		if (depth == 0 && !board.isInCheck(board.isWhiteToMove()))
			return settle(board, alpha, beta);
		chessMoveList list;
		board.possibleMoves(list);
		sortCaptures(board, list);
		int best = -MATE * 2;
		for (int i = 0; i < list.count; i++) {
			chessBoard next = board;
			next.play(list.moves[i]);
			if (next.isInCheck(board.isWhiteToMove()))
				continue;
			int score = depth == 0 ? -settle(next, -beta, -alpha) : -search(next, depth - 1, -beta, -alpha, played + 1);
			if (score > best)
				best = score;
			if (score > alpha)
				alpha = score;
			if (alpha >= beta)
				break;
		}
		if (best == -MATE * 2)//no legal move: checkmate, or stalemate
			return board.isInCheck(board.isWhiteToMove()) ? -MATE + played : 0;
		return best;
	}
public:
	chessBot(mt19937& source) : random(source) {}
	//the usual count: pawn 1, knight and bishop 3, rook 5, queen 9
	static int pieceValue(char piece) {
		switch (toupper(piece)) {
		case 'P': return 1;
		case 'N': case 'B': return 3;
		case 'R': return 5;
		case 'Q': return 9;
		}
		return 0;
	}
	static const myVector<chessOpening>& openings() {
		static const myVector<chessOpening> book = [] {
			myVector<chessOpening> list;
			list.push_back({ "Ruy Lopez", "e4 e5 Nf3 Nc6 Bb5 a6 Ba4 Nf6 O-O Be7 Re1 b5 Bb3 d6" });
			list.push_back({ "Italian Game", "e4 e5 Nf3 Nc6 Bc4 Bc5 c3 Nf6 d3 d6 O-O O-O" });
			list.push_back({ "Scotch Game", "e4 e5 Nf3 Nc6 d4 exd4 Nxd4 Nf6 Nc3 Bb4 Nxc6 bxc6 Bd3" });
			list.push_back({ "Sicilian Defence, Najdorf", "e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6 Be2 e5 Nb3 Be7" });
			list.push_back({ "French Defence", "e4 e6 d4 d5 Nc3 Nf6 Bg5 Be7 e5 Nfd7 Bxe7 Qxe7" });
			list.push_back({ "Caro-Kann Defence", "e4 c6 d4 d5 Nc3 dxe4 Nxe4 Bf5 Ng3 Bg6 Nf3 Nd7" });
			list.push_back({ "Scandinavian Defence", "e4 d5 exd5 Qxd5 Nc3 Qa5 d4 Nf6 Nf3 c6 Bc4 Bf5" });
			list.push_back({ "Nimzo-Indian Defence", "d4 Nf6 c4 e6 Nc3 Bb4 e3 O-O Bd3 d5 Nf3 c5 O-O" });
			list.push_back({ "Queen's Gambit Declined", "d4 d5 c4 e6 Nc3 Nf6 Bg5 Be7 e3 O-O Nf3 h6 Bh4" });
			list.push_back({ "King's Indian Defence", "d4 Nf6 c4 g6 Nc3 Bg7 e4 d6 Nf3 O-O Be2 e5 O-O" });
			list.push_back({ "Slav Defence", "d4 d5 c4 c6 Nf3 Nf6 Nc3 dxc4 a4 Bf5 e3 e6 Bxc4 Bb4" });
			list.push_back({ "London System", "d4 d5 Nf3 Nf6 Bf4 e6 e3 Bd6 Bg3 O-O Nbd2 c5 c3 Nc6" });
			list.push_back({ "English Opening", "c4 e5 Nc3 Nf6 Nf3 Nc6 g3 d5 cxd5 Nxd5 Bg2 Nb6 O-O Be7" });
			return list;
		}();
		return book;
	}
	chessOpening chooseOpening() {
		return openings().at(randomBetween(0, openings().size() - 1));
	}
	// findMove returns the legal move written as text, for example "Nf3", false if there is none
	static bool findMove(const chessBoard& board, string text, chessMove& move) {
		chessMoveList list;
		board.legalMoves(list);
		for (int i = 0; i < list.count; i++) {
			string notation = board.notation(list.moves[i]);
			if (notation == text || notation == text + "+" || notation == text + "#") {
				move = list.moves[i];
				return true;
			}
		}
		return false;
	}
	// chooseMove picks a move, the position must have at least one legal move
	// earlier holds the keys of the positions so far, a player who is ahead avoids repeating them
	chessMove chooseMove(const chessBoard& board, const myVector<string>& earlier) {
		int pieces = 0;
		for (int i = 0; i < 64; i++)
			pieces += board.at(i) != '.' ? 1 : 0;
		int depth = pieces <= 5 ? 4 : pieces <= 9 ? 3 : 2;//few pieces leave few moves, so look further
		bool easyWin = board.hasOnlyKing(!board.isWhiteToMove());
		//how much worse than the best a move may be, in hundredths of a pawn
		int slack = easyWin ? 0 : randomBetween(1, 100) <= 12 ? 300 : 25;
		chessMoveList list;
		board.legalMoves(list);
		sortCaptures(board, list);
		int scores[256];
		int best = -MATE * 2;
		for (int i = 0; i < list.count; i++) {
			chessBoard next = board;
			next.play(list.moves[i]);
			int lowest = best - slack - 1;//anything below can't be chosen, so its exact score is not needed
			scores[i] = -search(next, depth - 1, -MATE * 2, -lowest, 1);
			if (scores[i] > lowest) {
				string key = next.positionKey();
				for (int j = 0; j < earlier.size(); j++) {
					if (earlier.at(j) == key)
						scores[i] = 0;
				}
			}
			if (scores[i] > best)
				best = scores[i];
		}
		int chosen = -1, chosenScore = 0;
		for (int i = 0; i < list.count; i++) {
			if (scores[i] < best - slack || (best > MATE / 2 && scores[i] != best))//never pass up a checkmate
				continue;
			int score = scores[i] + randomBetween(0, slack);
			if (chosen == -1 || score > chosenScore) {
				chosen = i;
				chosenScore = score;
			}
		}
		return list.moves[chosen];
	}
	// chooseTime is how long the player thinks, in milliseconds. It can be more than is left on the clock.
	int chooseTime(int clockLeft, int startTime, int increment, bool knownMove) {
		int shortest = 280 + startTime / 600;//nobody moves instantly, which is how clocks run out in bullet
		int usual = clockLeft / 45 + increment * 7 / 10;
		if (knownMove)
			usual /= 5;
		//most moves take less than usual, a few take up to three times as long
		int percent = randomBetween(1, 10) == 1 ? randomBetween(150, 300) : randomBetween(25, 135);
		return shortest + randomBetween(0, shortest) + (int)((long long)usual * percent / 100);
	}
};
