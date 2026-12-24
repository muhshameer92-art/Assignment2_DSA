// HashTable header, username to player lookup using double hashing and lazy deletion, average O(1)
#pragma once
#include <iostream>
#include <string>
#include <cstdlib>
#include "person.h"
using namespace std;

class HashTable {
private:
	struct Bucket {
		person* player;
		int status;
		// Bucket constructor makes an empty slot, O(1)
		Bucket() {
			player = NULL;
			status = 0;
		}
	};
	static const int BUCKET_EMPTY = 0;
	static const int BUCKET_OCCUPIED = 1;
	static const int BUCKET_DELETED = 2;
	static const int M = 101;
	static const long long P = 1000000007LL;
	Bucket table[M];
	int count;
	long long a1;
	long long b1;
	long long a2;
	long long b2;

	// randomInRange picks a random number between low and high inclusive, O(1)
	long long randomInRange(long long low, long long high) {
		long long big = (long long)rand() * 32768LL + (long long)rand();
		return low + big % (high - low + 1);
	}
	// stringToNumber turns a username into a polynomial rolling key, O(L) for length L
	long long stringToNumber(const string& username) {
		long long key = 0;
		for (int i = 0; i < (int)username.length(); i++) {
			key = (key * 31LL + (long long)(unsigned char)username[i]) % P;
		}
		return key;
	}
	// h1 gives the starting slot from 0 to M minus 1, O(1)
	int h1(long long key) {
		return (int)(((a1 * key + b1) % P) % M);
	}
	// h2 gives the jump step from 1 to M minus 1 and is never zero, O(1)
	int h2(long long key) {
		return 1 + (int)(((a2 * key + b2) % P) % (M - 1));
	}
	// probeIndex gives the slot for attempt number i of double hashing, O(1)
	int probeIndex(int start, int step, int i) {
		return (start + i * step) % M;
	}
	// findIndex returns the slot holding the username or minus 1, O(1) average
	int findIndex(const string& username) {
		long long key = stringToNumber(username);
		int start = h1(key);
		int step = h2(key);
		for (int i = 0; i < M; i++) {
			int idx = probeIndex(start, step, i);
			if (table[idx].status == BUCKET_EMPTY)
				return -1;
			if (table[idx].status == BUCKET_OCCUPIED && table[idx].player->getUsername() == username)
				return idx;
		}
		return -1;
	}
public:
	// HashTable constructor locks the random universal hash constants, O(M)
	HashTable() {
		count = 0;
		a1 = randomInRange(1, 100000);
		a2 = randomInRange(1, 100000);
		b1 = randomInRange(0, 100000);
		b2 = randomInRange(0, 100000);
	}
	// insertPlayer registers a player pointer by username and rejects duplicates, O(1) average
	bool insertPlayer(person* p) {
		if (!p)
			return false;
		string username = p->getUsername();
		if (findIndex(username) != -1) {
			cout << "Username already exists in hash table!" << endl;
			return false;
		}
		long long key = stringToNumber(username);
		int start = h1(key);
		int step = h2(key);
		for (int i = 0; i < M; i++) {
			int idx = probeIndex(start, step, i);
			if (table[idx].status != BUCKET_OCCUPIED) {
				table[idx].player = p;
				table[idx].status = BUCKET_OCCUPIED;
				count++;
				return true;
			}
		}
		cout << "Hash table is full!" << endl;
		return false;
	}
	// searchByName returns the matching player or nullptr, O(1) average
	person* searchByName(string username) {
		int idx = findIndex(username);
		if (idx == -1)
			return nullptr;
		return table[idx].player;
	}
	// removeByName marks the slot as deleted so probe chains stay intact, O(1) average
	bool removeByName(string username) {
		int idx = findIndex(username);
		if (idx == -1)
			return false;
		table[idx].player = NULL;
		table[idx].status = BUCKET_DELETED;
		count--;
		return true;
	}
	// isFull tells if every slot is holding a player, O(1)
	bool isFull() {
		return count >= M;
	}
	// getCount gives the number of stored players, O(1)
	int getCount() {
		return count;
	}
	// getCapacity gives the fixed bucket array size, O(1)
	int getCapacity() {
		return M;
	}
	// displayTable prints every occupied slot with its username, O(M)
	void displayTable() {
		cout << "<==(HASH TABLE " << count << " of " << M << " slots used)==>" << endl;
		for (int i = 0; i < M; i++) {
			if (table[i].status == BUCKET_OCCUPIED)
				cout << "Slot " << i << " holds " << table[i].player->getUsername() << endl;
		}
	}
};
