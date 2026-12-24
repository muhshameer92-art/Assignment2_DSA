//Tests for saving and loading the club
//Run from the repository folder: g++ -std=c++20 tests/StorageTest.cpp -o StorageTest && ./StorageTest
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include "../Assignment2_DSA/ClubManager.h"
using namespace std;

const string FILE_NAME = "storage_test.txt";
int failures = 0;

void check(bool passed, string what) {
	if (!passed) {
		cout << "FAILED: " << what << endl;
		failures++;
	}
}
void cleanUp() {
	filesystem::remove_all(FILE_NAME);
	filesystem::remove(FILE_NAME + ".tmp");
	filesystem::remove(FILE_NAME + ".damaged");
	filesystem::remove(FILE_NAME + ".damaged2");
}
string readFile(string name) {
	ifstream in(name);
	stringstream text;
	text << in.rdbuf();
	return text.str();
}
void writeFile(string text) {
	ofstream out(FILE_NAME, ios::binary);
	out << text;
}
bool sameList(playerListResult a, playerListResult b) {
	if (a.players.size() != b.players.size())
		return false;
	for (int i = 0; i < a.players.size(); i++) {
		if (!(a.players.at(i) == b.players.at(i)))
			return false;
	}
	return true;
}
//compares two clubs through every structure
void checkSameClub(clubManager& a, clubManager& b) {
	check(sameList(a.getDirectory(), b.getDirectory()), "roster (BST)");
	check(sameList(a.getLeaderBoard(), b.getLeaderBoard()), "leaderboard (AVL)");
	check(sameList(a.getTopK(200), b.getTopK(200)), "top K (heap)");
	check(sameList(a.getRecentEvents(), b.getRecentEvents()), "recent events forward");
	check(sameList(a.getRecentEventsBackward(), b.getRecentEventsBackward()), "recent events backward");
	playerListResult all = a.getDirectory();
	for (int i = 0; i < all.players.size(); i++) {
		playerResult found = b.findPlayerByHash(all.players.at(i).getUsername());
		check(found.success() && found.player == all.players.at(i), "hash table lookup");
	}
}
void testMissingFile() {
	cleanUp();
	clubManager club;
	check(club.openClub(FILE_NAME).success(), "missing file starts a new club");
	check(club.getDirectory().players.size() == 0, "new club is empty");
	check(club.registerPlayer("ali", 0, 0, 0, 0).player.getPlayerID() == 1, "first id is 1");
	check(filesystem::exists(FILE_NAME), "file is created on the first change");
}
void testReopen() {
	cleanUp();
	clubManager club;
	club.openClub(FILE_NAME);
	string names[] = { "sara", "ali khan", "zain", "omar", "hina", "bilal" };
	for (int i = 0; i < 6; i++)
		club.registerPlayer(names[i], i * 5 - 10, i, 1, 2);
	for (int i = 0; i < 30; i++)
		club.conductMatch(names[i % 6], names[(i * 2 + 1) % 6]);
	club.bringForward("zain");
	club.removePlayer("omar");
	club.removePlayer("bilal");//newest player, so the next id can't be guessed from the list
	clubManager again;
	check(again.openClub(FILE_NAME).success(), "saved club opens");
	check(again.getDirectory().players.size() == 4, "4 players are left");
	checkSameClub(club, again);
	//the reopened club must keep working, and must not reuse the id of a removed player
	check(again.registerPlayer("ALI KHAN", 0, 0, 0, 0).status == clubStatus::usernameTaken, "loaded name is taken");
	check(again.registerPlayer("noor", 0, 0, 0, 0).player.getPlayerID() == 7, "next id continues at 7");
	again.conductMatch("noor", "sara");
	again.removePlayer("zain");
	clubManager third;
	third.openClub(FILE_NAME);
	checkSameClub(again, third);
	check(third.openClub(FILE_NAME).status == clubStatus::alreadyOpen, "second open is refused");
}
void testEmptyAndFullClub() {
	cleanUp();
	clubManager club;
	club.openClub(FILE_NAME);
	club.registerPlayer("ali", 0, 0, 0, 0);
	club.removePlayer("ali");
	clubManager empty;
	check(empty.openClub(FILE_NAME).success(), "empty club opens");
	check(empty.registerPlayer("sara", 0, 0, 0, 0).player.getPlayerID() == 2, "empty club remembers the next id");
	for (int i = 0; i < 100; i++)
		empty.registerPlayer("player" + to_string(i), i, 0, 0, 0);
	clubManager full;
	check(full.openClub(FILE_NAME).success(), "full club opens");
	checkSameClub(empty, full);
	check(full.registerPlayer("extra", 0, 0, 0, 0).status == clubStatus::clubFull, "full club is still full");
}
void checkDamaged(string text, string what) {
	cleanUp();
	writeFile(text);
	clubManager club;
	check(club.openClub(FILE_NAME).status == clubStatus::fileDamaged, what);
	check(club.getDirectory().players.size() == 0, what + ": club starts empty");
	check(club.registerPlayer("new", 0, 0, 0, 0).success(), what + ": club is usable");
	check(readFile(FILE_NAME + ".damaged") == text, what + ": damaged file is kept");
	clubManager again;
	check(again.openClub(FILE_NAME).success() && again.getDirectory().players.size() == 1, what + ": new save works");
}
void testDamagedFile() {
	string head = "CHESSCLUB 1\nNEXTID 3\nPLAYERS 2\n";
	string ali = "1 25 1 0 0 ALI\n";
	string sara = "3 -25 0 1 0 SARA\n";
	string tail = "EVENTS 2\n3\n1\nEND\n";
	string good = head + ali + sara + tail;
	//a file cut short anywhere is noticed (the last \n alone doesn't matter)
	for (int i = 0; i < (int)good.length() - 1; i++)
		checkDamaged(good.substr(0, i), "file cut after " + to_string(i) + " characters");
	checkDamaged("hello\n", "not a club file");
	checkDamaged(string("\0\1\2\377", 4), "binary file");
	checkDamaged("CHESSCLUB 2\nNEXTID 0\nPLAYERS 0\nEVENTS 0\nEND\n", "unknown version");
	checkDamaged(head + ali + "x -25 0 1 0 SARA\n" + tail, "letters in place of a number");
	checkDamaged(head + ali + "3 99999999999999 0 1 0 SARA\n" + tail, "number too large");
	checkDamaged(head + ali + "3 -25 0 -1 0 SARA\n" + tail, "negative losses");
	checkDamaged(head + ali + "3 -25 0 1 0\n" + tail, "username missing");
	checkDamaged(head + ali + "3 -25 0 1 0 ALI\n" + tail, "username twice");
	checkDamaged(head + ali + "1 -25 0 1 0 SARA\n" + tail, "id twice");
	checkDamaged(head + ali + "4 -25 0 1 0 SARA\n" + tail, "id above the next id");
	checkDamaged(head + ali + sara + "EVENTS 2\n3\n3\nEND\n", "event twice");
	checkDamaged(head + ali + sara + "EVENTS 2\n3\n2\nEND\n", "event of an unknown player");
	checkDamaged(head + ali + sara + "EVENTS 1\n3\nEND\n", "event missing");
	checkDamaged("CHESSCLUB 1\nNEXTID 3\nPLAYERS 2000000000\n" + ali, "player count too large");
	//windows line endings are fine
	cleanUp();
	string windows = "";
	for (int i = 0; i < (int)good.length(); i++)
		windows += good[i] == '\n' ? string("\r\n") : string(1, good[i]);
	writeFile(windows);
	clubManager club;
	check(club.openClub(FILE_NAME).success() && club.findPlayer("sara").success(), "windows line endings");
	//an older damaged file is not replaced by a newer one
	checkDamaged("first\n", "first damaged file");
	writeFile("second\n");
	clubManager second;
	second.openClub(FILE_NAME);
	check(readFile(FILE_NAME + ".damaged") == "first\n" && readFile(FILE_NAME + ".damaged2") == "second\n", "both damaged files are kept");
}
void testTooManyPlayers() {
	cleanUp();
	string text = "CHESSCLUB 1\nNEXTID 102\nPLAYERS 102\n";
	string events = "EVENTS 102\n";
	for (int i = 1; i <= 102; i++) {
		text += to_string(i) + " 0 0 0 0 P" + to_string(i) + "\n";
		events += to_string(i) + "\n";
	}
	text += events + "END\n";
	writeFile(text);
	clubManager club;
	check(club.openClub(FILE_NAME).status == clubStatus::clubFull, "102 players are refused");
	club.registerPlayer("ali", 0, 0, 0, 0);
	check(readFile(FILE_NAME) == text, "the large file is left alone");
}
void testSaveProblems() {
	cleanUp();
	filesystem::create_directory(FILE_NAME);//a folder can't be opened as a file
	clubManager blocked;
	check(blocked.openClub(FILE_NAME).status == clubStatus::fileBlocked, "blocked file is reported");
	check(blocked.registerPlayer("ali", 0, 0, 0, 0).success(), "blocked club still works");
	cleanUp();
	clubManager club;
	club.openClub("no_such_folder/club.txt");
	playerResult result = club.registerPlayer("ali", 0, 0, 0, 0);
	check(result.success() && result.message.find("could not be saved") != string::npos, "failed save is reported");
	clubManager memoryOnly;
	check(memoryOnly.registerPlayer("ali", 0, 0, 0, 0).message == "Player registered successfully!", "no file, no warning");
	check(!memoryOnly.saveClub(), "nothing to save without a file");
}
int main() {
	testMissingFile();
	testReopen();
	testEmptyAndFullClub();
	testDamagedFile();
	testTooManyPlayers();
	testSaveProblems();
	cleanUp();
	if (failures == 0)
		cout << "All storage tests passed!" << endl;
	return failures == 0 ? 0 : 1;
}
