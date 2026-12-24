// Storage header, saves the club to a simple text file and reads it back
#pragma once
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cctype>
#include <filesystem>//exists() and rename()
#include "vector.h"
#include "person.h"
using namespace std;

/*
File layout (one player per line, the username is last so it may contain spaces):
	CHESSCLUB 1
	NEXTID 3
	PLAYERS 2
	1 25 1 0 0 ALI              -> id score wins losses draws username
	3 -25 0 1 0 SARA
	EVENTS 2
	3                           -> player ids, head of the notice board first
	1
	END
*/
enum loadResult {
	LOAD_OK,
	LOAD_MISSING,//no file yet, normal on the first run
	LOAD_DAMAGED,//file is there but its content makes no sense
	LOAD_BLOCKED//file is there but it can't be opened
};

class Storage {
private:
	// readLine reads one line and drops the \r that windows files carry, O(L)
	bool readLine(istream& in, string& line) {
		if (!getline(in, line))
			return false;
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		return true;
	}
	// readHeader reads a line like "PLAYERS 12" and gives back the number, O(1)
	bool readHeader(istream& in, string word, int& number) {
		string line, found, extra;
		if (!readLine(in, line))
			return false;
		istringstream parts(line);
		if (!(parts >> found >> number) || parts >> extra)
			return false;
		return found == word && number >= 0;
	}
	// readPlayer turns one line into a new person or nullptr if the line is damaged, O(L)
	person* readPlayer(istream& in) {
		string line, user;
		int id, score, wins, losses, draws;
		if (!readLine(in, line))
			return nullptr;
		istringstream parts(line);
		if (!(parts >> id >> score >> wins >> losses >> draws))
			return nullptr;
		if (parts.get() != ' ' || !getline(parts, user) || !validName(user))
			return nullptr;
		if (id <= 0 || wins < 0 || losses < 0 || draws < 0)
			return nullptr;
		return new person(id, user, score, wins, losses, draws);
	}
	// findByID returns the player with this id or nullptr, O(n)
	person* findByID(const myVector<person*>& list, int id) {
		for (int i = 0; i < list.size(); i++) {
			if (list.at(i)->getPlayerID() == id)
				return list.at(i);
		}
		return nullptr;
	}
	// nameExists tells if a player already has this username, O(n)
	bool nameExists(const myVector<person*>& list, string user) {
		for (int i = 0; i < list.size(); i++) {
			if (list.at(i)->getUsername() == user)
				return true;
		}
		return false;
	}
	// readAll fills the lists and stops at the first thing that is wrong, O(n^2)
	bool readAll(istream& in, myVector<person*>& players, myVector<person*>& events, int& nextID) {
		int version, total, id;
		string line;
		if (!readHeader(in, "CHESSCLUB", version) || version != 1)
			return false;
		if (!readHeader(in, "NEXTID", nextID) || !readHeader(in, "PLAYERS", total))
			return false;
		for (int i = 0; i < total; i++) {
			person* p = readPlayer(in);
			if (!p)
				return false;
			//ids and usernames must be unique, and no id can be newer than the last one given out
			if (p->getPlayerID() > nextID || findByID(players, p->getPlayerID()) || nameExists(players, p->getUsername())) {
				delete p;
				return false;
			}
			players.push_back(p);
		}
		if (!readHeader(in, "EVENTS", id) || id != total)
			return false;
		for (int i = 0; i < total; i++) {
			string extra;
			if (!readLine(in, line))
				return false;
			istringstream parts(line);
			if (!(parts >> id) || parts >> extra)
				return false;
			person* p = findByID(players, id);
			if (!p || findByID(events, id))//every player appears exactly once
				return false;
			events.push_back(p);
		}
		return readLine(in, line) && line == "END";//a file that was cut short has no END
	}
public:
	// validName tells if a username is safe to keep on one line of the file, O(L)
	static bool validName(const string& user) {
		if (user.empty() || user.front() == ' ' || user.back() == ' ')
			return false;
		for (int i = 0; i < (int)user.length(); i++) {
			if (iscntrl((unsigned char)user[i]) || islower((unsigned char)user[i]))//clubManager keeps names in capitals
				return false;
		}
		return true;
	}
	// save writes a temporary file first, so a crash midway can't ruin the old save, O(n)
	bool save(string fileName, const myVector<person*>& players, const myVector<person*>& events, int nextID) {
		string tempName = fileName + ".tmp";
		ofstream out(tempName);
		if (!out)
			return false;
		out << "CHESSCLUB 1\n";
		out << "NEXTID " << nextID << "\n";
		out << "PLAYERS " << players.size() << "\n";
		for (int i = 0; i < players.size(); i++) {
			person* p = players.at(i);
			out << p->getPlayerID() << " " << p->getScore() << " " << p->getWins() << " "
				<< p->getLosses() << " " << p->getDraws() << " " << p->getUsername() << "\n";
		}
		out << "EVENTS " << events.size() << "\n";
		for (int i = 0; i < events.size(); i++)
			out << events.at(i)->getPlayerID() << "\n";
		out << "END\n";
		out.close();
		if (!out)//disk full or similar, the old save is still untouched
			return false;
		error_code problem;
		filesystem::rename(tempName, fileName, problem);//replaces the old save in one step
		return !problem;
	}
	// load fills the lists with new person objects that the caller must delete, O(n^2)
	// the lists stay empty unless the result is LOAD_OK
	loadResult load(string fileName, myVector<person*>& players, myVector<person*>& events, int& nextID) {
		error_code problem;
		bool present = filesystem::exists(fileName, problem);
		if (problem)
			return LOAD_BLOCKED;
		if (!present)
			return LOAD_MISSING;
		if (filesystem::is_directory(fileName, problem))
			return LOAD_BLOCKED;
		ifstream in(fileName);
		if (!in)
			return LOAD_BLOCKED;
		myVector<person*> loaded, order;
		int lastID = 0;
		if (!readAll(in, loaded, order, lastID)) {
			for (int i = 0; i < loaded.size(); i++)
				delete loaded.at(i);
			return LOAD_DAMAGED;
		}
		players = loaded;
		events = order;
		nextID = lastID;
		return LOAD_OK;
	}
	// setAside renames a damaged file so it is kept and never saved over, returns the new name or ""
	string setAside(string fileName) {
		error_code problem;
		string newName = fileName + ".damaged";
		for (int i = 2; filesystem::exists(newName, problem); i++)
			newName = fileName + ".damaged" + to_string(i);
		filesystem::rename(fileName, newName, problem);
		return problem ? "" : newName;
	}
};
