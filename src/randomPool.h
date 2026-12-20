#ifndef RANDOM_POOL_H
#define RANDOM_POOL_H

#include <vector>
#include <random>
#include <numeric>
#include <algorithm>
#include <stdexcept>

class RandomIdPool {
    std::vector<int> pool; // [0..activeCount-1] = used, [activeCount..N-1] = free
    std::vector<int> pos;  // pos[id] = current index of id inside pool
    int activeCount = 0;

public:
    explicit RandomIdPool(int capacity) : pool(capacity), pos(capacity) {
        std::iota(pool.begin(), pool.end(), 0);
        std::iota(pos.begin(), pos.end(), 0);
    }

    // O(1) - Picks a random unused ID and marks it used
    int acquire(std::mt19937& gen) {
        if (activeCount >= static_cast<int>(pool.size())) {
            throw std::runtime_error("No free locations left!");
        }
        std::uniform_int_distribution<int> dist(activeCount, static_cast<int>(pool.size()) - 1);
        int randIdx = dist(gen);

        swapAt(activeCount, randIdx);
        return pool[activeCount++];
    }

    // O(1) - Returns a previously acquired ID back to the free pool
    void release(int id) {
        int idx = pos[id];
        if (idx >= activeCount) {
            return; // already free
        }
        activeCount--;
        swapAt(idx, activeCount);
    }

    bool hasFree() const { return activeCount < static_cast<int>(pool.size()); }
    int activeSize() const { return activeCount; }

private:
    void swapAt(int i, int j) {
        std::swap(pool[i], pool[j]);
        pos[pool[i]] = i;
        pos[pool[j]] = j;
    }
};

#endif