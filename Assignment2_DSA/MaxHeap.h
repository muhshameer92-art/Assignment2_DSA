// MaxHeap header, array based max heap on player score for the top K leaderboard
#pragma once
#include <iostream>
#include "person.h"
#include "vector.h"
using namespace std;

class MaxHeap {
private:
	person** data;
	int capacity;
	int size;

	// parentOf gives the parent index, O(1)
	int parentOf(int i) {
		return (i - 1) / 2;
	}
	// leftOf gives the left child index, O(1)
	int leftOf(int i) {
		return 2 * i + 1;
	}
	// rightOf gives the right child index, O(1)
	int rightOf(int i) {
		return 2 * i + 2;
	}
	// ranksHigher compares score first and then smaller player id wins ties, O(1)
	bool ranksHigher(person* a, person* b) {
		if (a->getScore() != b->getScore())
			return a->getScore() > b->getScore();
		return a->getPlayerID() < b->getPlayerID();
	}
	// swapNodes exchanges two heap positions, O(1)
	void swapNodes(int i, int j) {
		person* temp = data[i];
		data[i] = data[j];
		data[j] = temp;
	}
	// grow doubles the array capacity, O(n)
	void grow() {
		person** bigger = new person * [capacity * 2];
		for (int i = 0; i < size; i++)
			bigger[i] = data[i];
		delete[] data;
		data = bigger;
		capacity = capacity * 2;
	}
	// siftUp moves a node up until its parent ranks higher, O(log n)
	void siftUp(int index) {
		while (index > 0 && ranksHigher(data[index], data[parentOf(index)])) {
			swapNodes(index, parentOf(index));
			index = parentOf(index);
		}
	}
	// siftDown moves a node down until both children rank lower, O(log n)
	void siftDown(int index) {
		while (true) {
			int best = index;
			int left = leftOf(index);
			int right = rightOf(index);
			if (left < size && ranksHigher(data[left], data[best]))
				best = left;
			if (right < size && ranksHigher(data[right], data[best]))
				best = right;
			if (best == index)
				return;
			swapNodes(index, best);
			index = best;
		}
	}
	// findIndex searches the array for a player pointer, O(n)
	int findIndex(person* p) {
		for (int i = 0; i < size; i++) {
			if (data[i] == p)
				return i;
		}
		return -1;
	}
	// copyFrom makes a deep copy of the pointer array, O(n)
	void copyFrom(const MaxHeap& other) {
		capacity = other.capacity;
		size = other.size;
		data = new person * [capacity];
		for (int i = 0; i < size; i++)
			data[i] = other.data[i];
	}
public:
	// MaxHeap constructor makes an empty heap, O(1)
	MaxHeap() {
		capacity = 8;
		size = 0;
		data = new person * [capacity];
	}
	// MaxHeap copy constructor duplicates the heap array, O(n)
	MaxHeap(const MaxHeap& other) {
		copyFrom(other);
	}
	// operator assignment duplicates the heap array, O(n)
	MaxHeap& operator=(const MaxHeap& other) {
		if (this == &other)
			return *this;
		delete[] data;
		copyFrom(other);
		return *this;
	}
	// MaxHeap destructor frees only the array and never the players, O(1)
	~MaxHeap() {
		delete[] data;
	}
	// insert adds a player at the end and sifts it up, O(log n)
	void insert(person* p) {
		if (!p)
			return;
		if (size == capacity)
			grow();
		data[size] = p;
		siftUp(size);
		size++;
	}
	// peekMax shows the top ranked player without removing, O(1)
	person* peekMax() {
		if (size == 0)
			return nullptr;
		return data[0];
	}
	// extractMax removes and returns the top ranked player, O(log n)
	person* extractMax() {
		if (size == 0)
			return nullptr;
		person* top = data[0];
		size--;
		data[0] = data[size];
		siftDown(0);
		return top;
	}
	// removePlayer deletes one player and restores heap order, O(n) search plus O(log n) fix
	bool removePlayer(person* p) {
		int idx = findIndex(p);
		if (idx == -1)
			return false;
		size--;
		if (idx == size)
			return true;
		data[idx] = data[size];
		siftUp(idx);
		siftDown(idx);
		return true;
	}
	// rebuildHeap restores heap order after scores changed, O(n)
	void rebuildHeap() {
		for (int i = size / 2 - 1; i >= 0; i--)
			siftDown(i);
	}
	// isEmpty tells if no players are stored, O(1)
	bool isEmpty() {
		return size == 0;
	}
	// getSize gives the number of stored players, O(1)
	int getSize() {
		return size;
	}
	// getTopK returns the best k players in rank order from a temporary copy, O(n + k log n)
	myVector<person*> getTopK(int k) {
		myVector<person*> result;
		MaxHeap temp(*this);
		while (k > 0 && !temp.isEmpty()) {
			result.push_back(temp.extractMax());
			k--;
		}
		return result;
	}
	// displayTopK prints ranks 1 to k from a temporary copy, O(n + k log n)
	void displayTopK(int k) {
		if (size == 0) {
			cout << "No players on the leaderboard yet!" << endl;
			return;
		}
		if (k <= 0) {
			cout << "k must be greater than 0!" << endl;
			return;
		}
		if (k > size) {
			cout << "Only " << size << " player(s) exist, showing all of them." << endl;
			k = size;
		}
		MaxHeap temp(*this);
		cout << "<==(TOP " << k << " LEADERBOARD)==>" << endl;
		for (int rank = 1; rank <= k; rank++) {
			person* p = temp.extractMax();
			cout << "Rank #" << rank << endl;
			cout << *p << endl;
		}
	}
};
