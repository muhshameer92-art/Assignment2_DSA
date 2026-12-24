// ChessBoard header, the rules of chess: where the pieces are, which moves are legal,
// and whether the king is in check. It knows nothing about players, clocks or scores.
#pragma once
#include <string>
#include <cctype>//toupper(), tolower(), isdigit(), isupper()
using namespace std;

//Squares are numbered 0 to 63 from White's side: a8 = 0, h8 = 7, a1 = 56, h1 = 63
//Pieces are letters: PNBRQK for White, pnbrqk for Black, and '.' is an empty square
struct chessMove {
	int from;
	int to;
	char promotion;//Q, R, B or N when a pawn reaches the last rank, otherwise 0
	chessMove(int f = 0, int t = 0, char promo = 0) {
		from = f;
		to = t;
		promotion = promo;
	}
	bool operator == (const chessMove& m) const {
		return from == m.from && to == m.to && promotion == m.promotion;
	}
};
//fixed array instead of myVector, the search fills thousands of these for every move played
struct chessMoveList {
	chessMove moves[256];//no chess position has more than 218 legal moves
	int count = 0;
	void add(int from, int to, char promotion = 0) {
		moves[count++] = chessMove(from, to, promotion);
	}
};

class chessBoard {
private:
	char squares[64];
	bool whiteToMove;
	bool canCastle[4];//White king side, White queen side, Black king side, Black queen side
	int enPassant;//square a pawn just jumped over, -1 if none
	int quietHalfMoves;//half moves since the last capture or pawn move, for the fifty-move rule
	int kingSquare[2];//White, Black

	static int rowOf(int square) {
		return square / 8;
	}
	static int columnOf(int square) {
		return square % 8;
	}
	static bool onBoard(int row, int column) {
		return row >= 0 && row < 8 && column >= 0 && column < 8;
	}
	bool isOwn(char piece, bool white) const {
		return piece != '.' && isWhite(piece) == white;
	}
	void addPawnMove(chessMoveList& list, int from, int to) const {
		if (rowOf(to) != 0 && rowOf(to) != 7) {
			list.add(from, to);
			return;
		}
		const char choices[4] = { 'Q', 'R', 'B', 'N' };
		for (int i = 0; i < 4; i++)
			list.add(from, to, choices[i]);
	}
	void addPawnMoves(chessMoveList& list, int from, bool capturesOnly) const {
		int forward = whiteToMove ? -1 : 1;
		int row = rowOf(from), column = columnOf(from);
		if (!onBoard(row + forward, column))
			return;
		int ahead = from + 8 * forward;
		bool promotes = rowOf(ahead) == 0 || rowOf(ahead) == 7;
		if (squares[ahead] == '.' && (!capturesOnly || promotes)) {
			addPawnMove(list, from, ahead);
			int startRow = whiteToMove ? 6 : 1;
			if (row == startRow && squares[ahead + 8 * forward] == '.')
				list.add(from, ahead + 8 * forward);
		}
		for (int side = -1; side <= 1; side += 2) {
			if (!onBoard(row + forward, column + side))
				continue;
			int target = ahead + side;
			if (isOwn(squares[target], !whiteToMove) || target == enPassant)
				addPawnMove(list, from, target);
		}
	}
	//steps from a square in the given directions, once for a king or knight, all the way for the others
	void addSteps(chessMoveList& list, int from, const int steps[][2], int directions, bool slides, bool capturesOnly) const {
		for (int i = 0; i < directions; i++) {
			int row = rowOf(from) + steps[i][0], column = columnOf(from) + steps[i][1];
			while (onBoard(row, column)) {
				int to = row * 8 + column;
				if (isOwn(squares[to], whiteToMove))
					break;
				if (squares[to] != '.' || !capturesOnly)
					list.add(from, to);
				if (squares[to] != '.' || !slides)
					break;
				row += steps[i][0];
				column += steps[i][1];
			}
		}
	}
	void addCastling(chessMoveList& list) const {
		int king = whiteToMove ? 60 : 4;
		int right = whiteToMove ? 0 : 2;
		if ((!canCastle[right] && !canCastle[right + 1]) || isAttacked(king, !whiteToMove))
			return;//a king may not castle out of check
		//the squares between must be empty, and the king may not pass over an attacked one
		if (canCastle[right] && squares[king + 1] == '.' && squares[king + 2] == '.' && !isAttacked(king + 1, !whiteToMove))
			list.add(king, king + 2);
		if (canCastle[right + 1] && squares[king - 1] == '.' && squares[king - 2] == '.' && squares[king - 3] == '.'
			&& !isAttacked(king - 1, !whiteToMove))
			list.add(king, king - 2);
	}
	static const int (*knightSteps())[2] {
		static const int steps[8][2] = { {-2,-1}, {-2,1}, {-1,-2}, {-1,2}, {1,-2}, {1,2}, {2,-1}, {2,1} };
		return steps;
	}
	//the first four are straight, the last four diagonal
	static const int (*lineSteps())[2] {
		static const int steps[8][2] = { {-1,0}, {1,0}, {0,-1}, {0,1}, {-1,-1}, {-1,1}, {1,-1}, {1,1} };
		return steps;
	}
public:
	chessBoard() {
		setPosition("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
	}
	// setPosition reads a position in FEN, the usual one-line text form
	// see https://en.wikipedia.org/wiki/Forsyth-Edwards_Notation, expects a valid one
	void setPosition(string fen) {
		for (int i = 0; i < 64; i++)
			squares[i] = '.';
		for (int i = 0; i < 4; i++)
			canCastle[i] = false;
		kingSquare[0] = kingSquare[1] = 0;
		size_t p = 0;
		for (int square = 0; p < fen.length() && fen[p] != ' '; p++) {
			if (fen[p] == '/')
				continue;
			if (isdigit((unsigned char)fen[p]))
				square += fen[p] - '0';
			else if (square < 64) {
				if (toupper(fen[p]) == 'K')
					kingSquare[fen[p] == 'K' ? 0 : 1] = square;
				squares[square++] = fen[p];
			}
		}
		string fields[4] = { "w", "-", "-", "0" };//side to move, castling, en passant, quiet half moves
		for (int i = 0; i < 4 && p < fen.length(); i++) {
			size_t end = fen.find(' ', p + 1);
			if (end == string::npos)
				end = fen.length();
			fields[i] = fen.substr(p + 1, end - p - 1);
			p = end;
		}
		whiteToMove = fields[0] == "w";
		const string rights = "KQkq";
		for (int i = 0; i < 4; i++)
			canCastle[i] = fields[1].find(rights[i]) != string::npos;
		enPassant = fields[2] == "-" ? -1 : (8 - (fields[2][1] - '0')) * 8 + (fields[2][0] - 'a');
		quietHalfMoves = stoi(fields[3]);
	}
	static bool isWhite(char piece) {
		return piece >= 'A' && piece <= 'Z';
	}
	static string squareName(int square) {
		return string(1, (char)('a' + columnOf(square))) + (char)('8' - rowOf(square));
	}
	char at(int square) const {
		return squares[square];
	}
	string getSquares() const {
		return string(squares, 64);
	}
	bool isWhiteToMove() const {
		return whiteToMove;
	}
	int getQuietHalfMoves() const {
		return quietHalfMoves;
	}
	int getKingSquare(bool white) const {
		return kingSquare[white ? 0 : 1];
	}
	// isAttacked looks outwards from the square for a piece that could capture on it
	bool isAttacked(int square, bool byWhite) const {
		int row = rowOf(square), column = columnOf(square);
		int pawnRow = byWhite ? row + 1 : row - 1;
		char pawn = byWhite ? 'P' : 'p', knight = byWhite ? 'N' : 'n', king = byWhite ? 'K' : 'k';
		char queen = byWhite ? 'Q' : 'q', rook = byWhite ? 'R' : 'r', bishop = byWhite ? 'B' : 'b';
		for (int side = -1; side <= 1; side += 2) {
			if (onBoard(pawnRow, column + side) && squares[pawnRow * 8 + column + side] == pawn)
				return true;
		}
		for (int i = 0; i < 8; i++) {
			int r = row + knightSteps()[i][0], c = column + knightSteps()[i][1];
			if (onBoard(r, c) && squares[r * 8 + c] == knight)
				return true;
		}
		for (int i = 0; i < 8; i++) {
			int r = row + lineSteps()[i][0], c = column + lineSteps()[i][1];
			for (int distance = 1; onBoard(r, c); distance++) {
				char piece = squares[r * 8 + c];
				if (piece != '.') {
					if (piece == queen || piece == (i < 4 ? rook : bishop) || (piece == king && distance == 1))
						return true;
					break;
				}
				r += lineSteps()[i][0];
				c += lineSteps()[i][1];
			}
		}
		return false;
	}
	bool isInCheck(bool white) const {
		return isAttacked(getKingSquare(white), !white);
	}
	// possibleMoves follows how the pieces move, but may leave the own king in check
	void possibleMoves(chessMoveList& list, bool capturesOnly = false) const {
		for (int from = 0; from < 64; from++) {
			if (!isOwn(squares[from], whiteToMove))
				continue;
			switch (toupper(squares[from])) {
			case 'P':
				addPawnMoves(list, from, capturesOnly);
				break;
			case 'N':
				addSteps(list, from, knightSteps(), 8, false, capturesOnly);
				break;
			case 'B':
				addSteps(list, from, lineSteps() + 4, 4, true, capturesOnly);
				break;
			case 'R':
				addSteps(list, from, lineSteps(), 4, true, capturesOnly);
				break;
			case 'Q':
				addSteps(list, from, lineSteps(), 8, true, capturesOnly);
				break;
			case 'K':
				addSteps(list, from, lineSteps(), 8, false, capturesOnly);
				break;
			}
		}
		if (!capturesOnly)
			addCastling(list);
	}
	// legalMoves keeps only the moves that don't leave the own king in check
	void legalMoves(chessMoveList& list) const {
		chessMoveList possible;
		possibleMoves(possible);
		for (int i = 0; i < possible.count; i++) {
			chessBoard next = *this;
			next.play(possible.moves[i]);
			if (!next.isInCheck(whiteToMove))
				list.add(possible.moves[i].from, possible.moves[i].to, possible.moves[i].promotion);
		}
	}
	bool hasLegalMove() const {
		chessMoveList list;
		legalMoves(list);
		return list.count > 0;
	}
	bool isEnPassant(const chessMove& move) const {
		return toupper(squares[move.from]) == 'P' && move.to == enPassant;
	}
	//square of the piece that the move takes, -1 if it takes nothing
	int captureSquare(const chessMove& move) const {
		if (isEnPassant(move))
			return rowOf(move.from) * 8 + columnOf(move.to);
		return squares[move.to] == '.' ? -1 : move.to;
	}
	bool isCastling(const chessMove& move) const {
		int distance = move.to - move.from;
		return toupper(squares[move.from]) == 'K' && (distance == 2 || distance == -2);
	}
	//where the rook stands before and after castling
	static chessMove castlingRook(const chessMove& king) {
		if (king.to > king.from)
			return chessMove(king.to + 1, king.to - 1);
		return chessMove(king.to - 2, king.to + 1);
	}
	// play makes a move that came from legalMoves or possibleMoves, O(1)
	void play(const chessMove& move) {
		char piece = squares[move.from];
		int taken = captureSquare(move);
		bool isPawn = piece == 'P' || piece == 'p';
		quietHalfMoves = isPawn || taken != -1 ? 0 : quietHalfMoves + 1;
		if (isCastling(move)) {
			chessMove rook = castlingRook(move);
			squares[rook.to] = squares[rook.from];
			squares[rook.from] = '.';
		}
		if (taken != -1)
			squares[taken] = '.';
		squares[move.from] = '.';
		squares[move.to] = piece;
		if (move.promotion)
			squares[move.to] = whiteToMove ? move.promotion : (char)tolower(move.promotion);
		if (piece == 'K' || piece == 'k') {
			kingSquare[whiteToMove ? 0 : 1] = move.to;
			canCastle[whiteToMove ? 0 : 2] = canCastle[whiteToMove ? 1 : 3] = false;
		}
		//a rook that moves or is taken can no longer castle
		const int corners[4] = { 63, 56, 7, 0 };
		for (int i = 0; i < 4; i++) {
			if (move.from == corners[i] || move.to == corners[i])
				canCastle[i] = false;
		}
		int distance = move.to - move.from;
		enPassant = isPawn && (distance == 16 || distance == -16) ? (move.from + move.to) / 2 : -1;
		whiteToMove = !whiteToMove;
	}
	// notation writes a legal move in standard algebraic notation, such as Nxf3+ or O-O
	string notation(const chessMove& move) const {
		string text;
		char piece = (char)toupper(squares[move.from]);
		bool takes = captureSquare(move) != -1;
		if (isCastling(move))
			text = move.to > move.from ? "O-O" : "O-O-O";
		else if (piece == 'P') {
			if (takes)
				text = string(1, (char)('a' + columnOf(move.from))) + "x";
			text += squareName(move.to);
			if (move.promotion)
				text += string("=") + move.promotion;
		}
		else {
			//when a second piece of the same kind could go there, say which one moved
			bool another = false, sameColumn = false, sameRow = false;
			chessMoveList legal;
			legalMoves(legal);
			for (int i = 0; i < legal.count; i++) {
				chessMove other = legal.moves[i];
				if (other.to != move.to || other.from == move.from || squares[other.from] != squares[move.from])
					continue;
				another = true;
				sameColumn = sameColumn || columnOf(other.from) == columnOf(move.from);
				sameRow = sameRow || rowOf(other.from) == rowOf(move.from);
			}
			text = string(1, piece);
			if (another && (!sameColumn || sameRow))
				text += squareName(move.from)[0];
			if (another && sameColumn)
				text += squareName(move.from)[1];
			if (takes)
				text += "x";
			text += squareName(move.to);
		}
		chessBoard next = *this;
		next.play(move);
		if (next.isInCheck(next.whiteToMove))
			text += next.hasLegalMove() ? "+" : "#";
		return text;
	}
	// positionKey is equal for two positions exactly when the repetition rule counts them as the same
	string positionKey() const {
		string key = getSquares() + (whiteToMove ? "w" : "b");
		for (int i = 0; i < 4; i++)
			key += canCastle[i] ? "1" : "0";
		if (enPassant != -1) {//only matters when a pawn can really take
			chessMoveList legal;
			legalMoves(legal);
			for (int i = 0; i < legal.count; i++) {
				if (isEnPassant(legal.moves[i]))
					return key + squareName(enPassant);
			}
		}
		return key;
	}
	bool hasOnlyKing(bool white) const {
		for (int i = 0; i < 64; i++) {
			if (isOwn(squares[i], white) && toupper(squares[i]) != 'K')
				return false;
		}
		return true;
	}
	// cannotBeWon: king against king, one extra knight or bishop, or only bishops on one square colour
	bool cannotBeWon() const {
		int knights = 0, lightBishops = 0, darkBishops = 0;
		for (int i = 0; i < 64; i++) {
			char piece = (char)toupper(squares[i]);
			if (piece == 'P' || piece == 'R' || piece == 'Q')
				return false;
			if (piece == 'N')
				knights++;
			if (piece == 'B')
				((rowOf(i) + columnOf(i)) % 2 == 0 ? lightBishops : darkBishops)++;
		}
		if (knights == 0)
			return lightBishops == 0 || darkBishops == 0;
		return knights == 1 && lightBishops + darkBishops == 0;
	}
};
