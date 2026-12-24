#pragma once
#include <iostream>
#include <algorithm>
#include <cctype>//toupper(), iscntrl()
#include <string>
#include <random>//mt19937, for the points and the players' choices during a match
#include "vector.h"//my own vector implementation
#include "person.h"
#include "NoticeBoard.h"
#include "ChessPlayerDirectory.h"
#include "LeaderBoard.h"
#include "HashTable.h"
#include "MaxHeap.h"
#include "ChessMatch.h"
#include "ClubResult.h"
#include "Storage.h"
using namespace std;

class clubManager {
private:
	myVector<person*> players;
	NoticeBoard list;
	chessPlayerDirectory indexBST;
	leaderBoard rankingAVL;
	HashTable nameTable;
	MaxHeap scoreHeap;
	int nextPlayerID;
	mt19937 random;
	Storage storage;
	string saveFile;//empty means nothing is saved
	//saves after a change and adds a warning to the message if that fails
	void autoSave(clubResult& result) {
		if (saveFile != "" && !saveClub())
			result.message += "\nWarning: this change could not be saved to " + saveFile + "!";
	}
	//removes spaces around the name and capitalizes it, so " ali" and "ALI" are the same user
	string cleanName(string name) {
		size_t first = name.find_first_not_of(" \t\r\n");
		if (first == string::npos)
			return "";
		size_t last = name.find_last_not_of(" \t\r\n");
		name = name.substr(first, last - first + 1);
		//took idea from https://www.digitalocean.com/community/tutorials/string-uppercase-lowercase-c-plus-plus
		//unsigned char because toupper is undefined for negative values (non-English letters)
		transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)toupper(c); });
		return name;
	}
	bool hasControlCharacter(string name) {
		for (int i = 0; i < (int)name.length(); i++) {
			if (iscntrl((unsigned char)name[i]))
				return true;
		}
		return false;
	}
	//copies the records so that callers never hold a pointer to a deleted player
	playerListResult makeList(const myVector<person*>& found, string message = "") {
		playerListResult result(clubStatus::ok, message);
		for (int i = 0; i < found.size(); i++)
			result.players.push_back(*found.at(i));
		return result;
	}
public:
	clubManager() {
		nextPlayerID = 0;
		random.seed(random_device{}());
	}
	~clubManager() {
		for (int i = 0; i < players.size(); i++)
			delete players.at(i);
	}
	// openClub loads the file into every structure and saves each later change to it, O(n^2)
	// call it once at the start, a clubManager that never calls it keeps nothing
	clubResult openClub(string fileName) {
		if (players.size() > 0 || saveFile != "")
			return clubResult(clubStatus::alreadyOpen, "A club is already open!");
		myVector<person*> loaded;
		myVector<person*> events;
		int lastID = 0;
		loadResult outcome = storage.load(fileName, loaded, events, lastID);
		if (outcome == LOAD_BLOCKED)
			return clubResult(clubStatus::fileBlocked, "Can't open " + fileName + ", changes will NOT be saved!");
		if (outcome == LOAD_DAMAGED) {
			string kept = storage.setAside(fileName);
			if (kept == "")//never save over a file that might still be repaired
				return clubResult(clubStatus::fileDamaged, fileName + " is damaged, changes will NOT be saved!");
			saveFile = fileName;
			return clubResult(clubStatus::fileDamaged, fileName + " is damaged, it was kept as " + kept + ". Starting an empty club.");
		}
		if (outcome == LOAD_MISSING) {
			saveFile = fileName;
			return clubResult(clubStatus::ok, "No saved club yet, starting a new one.");
		}
		if (loaded.size() > nameTable.getCapacity()) {
			for (int i = 0; i < loaded.size(); i++)
				delete loaded.at(i);
			return clubResult(clubStatus::clubFull, fileName + " has more players than the hash table can hold, changes will NOT be saved!");
		}
		players = loaded;
		nextPlayerID = lastID;
		for (int i = 0; i < players.size(); i++) {
			indexBST.insert(players.at(i));
			rankingAVL.insert(players.at(i));
			nameTable.insertPlayer(players.at(i));
			scoreHeap.insert(players.at(i));
		}
		for (int i = 0; i < events.size(); i++)
			list.push_back(events.at(i));//events come head first
		saveFile = fileName;
		return clubResult(clubStatus::ok, "Welcome back, " + to_string(players.size()) + " player(s) loaded.");
	}
	// saveClub writes the whole club to the open file, false if there is none or writing fails, O(n)
	bool saveClub() {
		if (saveFile == "")
			return false;
		return storage.save(saveFile, players, list.getForward(), nextPlayerID);
	}
	playerResult registerPlayer(string user, int scr, int win, int loss, int draw) {
		user = cleanName(user);
		if (user == "")
			return playerResult(clubStatus::emptyName, "No player is mentioned!");
		if (hasControlCharacter(user))
			return playerResult(clubStatus::invalidName, "Username can't contain line breaks or control characters!");
		if (win < 0 || loss < 0 || draw < 0)//score may be negative, match counts may not
			return playerResult(clubStatus::invalidStats, "Wins, losses and draws can't be negative!");
		if (indexBST.search(user))//checked AFTER capitalizing so "ali" and "ALI" are the same user
			return playerResult(clubStatus::usernameTaken, "Username taken");
		if (nameTable.isFull())
			return playerResult(clubStatus::clubFull, "Server capacity reached, hash table is full!");
		nextPlayerID++;
		person* p = new person(nextPlayerID, user, scr, win, loss, draw);
		players.push_back(p);
		list.push_front(p);//newest registration sits at the head
		indexBST.insert(p);
		rankingAVL.insert(p);
		nameTable.insertPlayer(p);
		scoreHeap.insert(p);
		playerResult result(clubStatus::ok, "Player registered successfully!", *p);
		autoSave(result);
		return result;
	}
	playerResult removePlayer(string user) {
		user = cleanName(user);
		if (user == "")
			return playerResult(clubStatus::emptyName, "No player is mentioned!");
		person* target = indexBST.search(user);
		if (!target)
			return playerResult(clubStatus::notFound, "Player not found!");
		playerResult result(clubStatus::ok, "Player removed successfully!", *target);
		//unlink from every structure BEFORE deleting the record
		rankingAVL.remove(target);
		nameTable.removeByName(target->getUsername());
		scoreHeap.removePlayer(target);
		indexBST.remove(target);
		list.remove(target->getPlayerID());
		myVector<person*> temp;
		for (int i = 0; i < players.size(); i++) {
			if (players.at(i) != target)
				temp.push_back(players.at(i));
		}
		players = temp;
		delete target;
		autoSave(result);
		return result;
	}
	// conductMatch plays a whole game of chess, user1 is White, and its ending decides who gets the points
	matchResult conductMatch(string user1, string user2, timeControl control = timeControl()) {
		user1 = cleanName(user1);
		user2 = cleanName(user2);
		if (user1 == "" || user2 == "")
			return matchResult(clubStatus::emptyName, "No player is mentioned!");
		if (user1 == user2)
			return matchResult(clubStatus::samePlayer, "A player can't play against themselves!");
		person* p1 = indexBST.search(user1);
		person* p2 = indexBST.search(user2);
		if (!p1 || !p2) {
			string missing = "";
			if (!p1)
				missing = user1 + " is not registered!";
			if (!p1 && !p2)
				missing += "\n";
			if (!p2)
				missing += user2 + " is not registered!";
			return matchResult(clubStatus::notFound, missing);
		}
		if (!control.isValid())
			return matchResult(clubStatus::invalidTime, "Choose 1 to " + to_string(timeControl::MAX_MINUTES)
				+ " minutes and 0 to " + to_string(timeControl::MAX_INCREMENT) + " extra seconds per move!");
		chessMatch match(user1, user2, control);
		match.playToTheEnd(random);
		matchResult result;
		result.game = match.getGame();
		int points = 10 + (int)(random() % 21);//random score between 10 and 30
		//old keys out of the AVL (keys depend on score & level)
		rankingAVL.remove(p1);
		rankingAVL.remove(p2);
		if (result.game.winner == 0) {
			p1->update_wins();
			p2->update_lost();
			p1->update_score(p1->getScore() + points);
			p2->update_score(p2->getScore() - points);
			result.winner = user1;
		}
		else if (result.game.winner == -1) {
			p1->update_draws();
			p2->update_draws();
			result.isDraw = true;
			result.message = "Match drawn between " + user1 + " and " + user2 + "!";
		}
		else {
			p2->update_wins();
			p1->update_lost();
			p2->update_score(p2->getScore() + points);
			p1->update_score(p1->getScore() - points);
			result.winner = user2;
		}
		if (!result.isDraw) {
			result.points = points;
			result.message = result.winner + " wins! (+" + to_string(points) + " / -" + to_string(points) + ")";
		}
		list.moveForward(p1->getPlayerID());
		list.moveForward(p2->getPlayerID());
		//new keys back into the AVL
		rankingAVL.insert(p1);
		rankingAVL.insert(p2);
		scoreHeap.rebuildHeap();
		result.player1 = *p1;
		result.player2 = *p2;
		autoSave(result);
		return result;
	}
	//find and get functions return the data, the reveal functions below them print it
	playerResult findPlayer(string name) {
		name = cleanName(name);
		if (name == "")
			return playerResult(clubStatus::emptyName, "No player is mentioned!");
		person* found = indexBST.search(name);
		if (!found)
			return playerResult(clubStatus::notFound, "Player not found!");
		return playerResult(clubStatus::ok, "", *found);
	}
	// findPlayerByHash is the same lookup through the hash table, O(1) average
	playerResult findPlayerByHash(string name) {
		name = cleanName(name);
		if (name == "")
			return playerResult(clubStatus::emptyName, "No player is mentioned!");
		person* found = nameTable.searchByName(name);
		if (!found)
			return playerResult(clubStatus::notFound, "Player not found!");
		return playerResult(clubStatus::ok, "", *found);
	}
	playerListResult getRecentEvents() {
		return makeList(list.getForward());
	}
	playerListResult getRecentEventsBackward() {
		return makeList(list.getBackward());
	}
	playerListResult getDirectory() {
		return makeList(indexBST.getInOrder());
	}
	playerListResult getDirectoryRange(string low, string high) {
		low = cleanName(low);
		high = cleanName(high);
		if (low > high)
			return playerListResult(clubStatus::invalidRange, "Invalid range!");
		return makeList(indexBST.getRange(low, high));
	}
	playerListResult getLeaderBoard() {
		return makeList(rankingAVL.getAscending());
	}
	playerListResult getLeaderBoardDescending() {
		return makeList(rankingAVL.getDescending());
	}
	playerResult getTopPlayer() {
		person* top = rankingAVL.getHighest();
		if (!top)
			return playerResult(clubStatus::notFound, "No players registered yet!");
		return playerResult(clubStatus::ok, "", *top);
	}
	playerResult getBottomPlayer() {
		person* bottom = rankingAVL.getLowest();
		if (!bottom)
			return playerResult(clubStatus::notFound, "No players registered yet!");
		return playerResult(clubStatus::ok, "", *bottom);
	}
	playerListResult getTopK(int k) {
		if (k <= 0)
			return playerListResult(clubStatus::invalidCount, "k must be greater than 0!");
		string message = "";
		if (k > players.size())
			message = "Only " + to_string(players.size()) + " player(s) exist, showing all of them.";
		return makeList(scoreHeap.getTopK(k), message);
	}
	playerListResult getNearbyPlayers(string name, int k) {
		name = cleanName(name);
		person* target = indexBST.search(name);
		if (!target)
			return playerListResult(clubStatus::notFound, "Player not found!");
		if (k <= 0)
			return playerListResult(clubStatus::invalidCount, "k must be greater than 0!");
		string message = "";
		if (k > players.size() - 1)
			message = "Only " + to_string(players.size() - 1) + " other player(s) exist, showing all of them.";
		return makeList(rankingAVL.Nearby_K_Opponents(target->getPlayerID(), k), message);
	}
	void revealNoticeBoard() {
		list.displayForward();
	}
	void revealNoticeBoardBackward() {
		list.displayBackward();
	}
	void revealRegisteredPlayers() {
		for (int i = 0; i < players.size(); i++) {
			cout << *players.at(i) << endl;
		}
	}
	void revealLeaderBoard() {
		rankingAVL.displayAscending();

	}
	void revealLeaderBoardDescending() {
		rankingAVL.displayDescending();
	}
	void revealDirectory() {
		if (players.size() == 0) {
			cout << "No players registered yet!" << endl;
			return;
		}
		indexBST.display();
	}
	void revealDirectoryRange(string low, string high) {
		low = cleanName(low);
		high = cleanName(high);
		indexBST.displayRange(low, high);
	}
	void revealTopPlayer() {
		rankingAVL.displayHighest();
	}
	void revealBottomPlayer() {
		rankingAVL.displayLowest();
	}
	void revealPlayer(string name) {
		playerResult found = findPlayer(name);
		if (!found.success()) {
			cout << found.message << endl;
			return;
		}
		cout << found.player << endl;
	}
	// revealPlayerByHash shows a profile using the hash table, O(1) average
	void revealPlayerByHash(string name) {
		playerResult found = findPlayerByHash(name);
		if (!found.success()) {
			cout << found.message << endl;
			return;
		}
		cout << "Found through hash table:" << endl;
		cout << found.player << endl;
	}
	// revealTopK shows the top k players from the max heap, O(n + k log n)
	void revealTopK(int k) {
		scoreHeap.displayTopK(k);
	}
	void revealNearbyPlayers(string name, int k) {
		playerListResult nearby = getNearbyPlayers(name, k);
		if (nearby.message != "")
			cout << nearby.message << endl;
		if (!nearby.success())
			return;
		if (nearby.players.size() == 0) {
			cout << "No opponents available!" << endl;
			return;
		}
		cout << "<==(NEAREST OPPONENTS FOR " << cleanName(name) << ")==>" << endl;
		for (int i = 0; i < nearby.players.size(); i++) {
			cout << nearby.players.at(i) << endl;
		}
	}
	playerResult bringForward(string name) {
		name = cleanName(name);
		if (name == "")
			return playerResult(clubStatus::emptyName, "No player is mentioned!");
		person* found = indexBST.search(name);
		if (!found)
			return playerResult(clubStatus::notFound, "Player not found!");
		list.moveForward(found->getPlayerID());
		playerResult result(clubStatus::ok, "Player brought forward!", *found);
		autoSave(result);
		return result;
	}
};
