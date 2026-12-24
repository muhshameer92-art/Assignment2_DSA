// ClubResult header, what clubManager hands back so any UI can use it without reading printed text
#pragma once
#include <string>
#include "vector.h"
#include "person.h"
using namespace std;

enum class clubStatus {
	ok,
	emptyName,
	invalidName,
	invalidStats,
	usernameTaken,
	clubFull,
	notFound,
	samePlayer,
	invalidCount,
	invalidRange,
	fileDamaged,
	fileBlocked,
	alreadyOpen
};
//base result: did it work, and the sentence to show the user
struct clubResult {
	clubStatus status;
	string message;
	clubResult(clubStatus s = clubStatus::ok, string msg = "") {
		status = s;
		message = msg;
	}
	bool success() const {
		return status == clubStatus::ok;
	}
};
//players below are copies, so a UI can keep them even after the player is removed
struct playerResult : clubResult {
	person player;
	playerResult(clubStatus s = clubStatus::ok, string msg = "", person p = person()) : clubResult(s, msg) {
		player = p;
	}
};
struct matchResult : clubResult {
	bool isDraw;
	string winner;//empty when the match is drawn
	int points;//gained by the winner and lost by the loser, 0 for a draw
	person player1;
	person player2;
	matchResult(clubStatus s = clubStatus::ok, string msg = "") : clubResult(s, msg) {
		isDraw = false;
		points = 0;
	}
};
struct playerListResult : clubResult {
	myVector<person> players;
	playerListResult(clubStatus s = clubStatus::ok, string msg = "") : clubResult(s, msg) {}
};
