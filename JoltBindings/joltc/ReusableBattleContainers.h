#pragma once

#include <absl/container/flat_hash_map.h>
#include <absl/container/flat_hash_set.h>
#include <atomic>

/*
Per-rdf scratch tables reuse one contiguous allocation instead of letting std::unordered_map's clear() destroy and
reallocate a node for every character/bullet/trap. Abseil's plain clear() releases tables at capacity >= 128, so
the wrappers clear with "erase(begin(), end())", which always reuses the backing array.
*/
template <class Key, class Value>
class ReusableHashMap : public absl::flat_hash_map<Key, Value> {
    using Base = absl::flat_hash_map<Key, Value>;
public:
    void clear() {
        this->erase(this->begin(), this->end());
    }
};

// flat_hash_map requires copyable mapped values; these hooks snapshot the atomic for the one-time rehash/relocation.
class BattleAtomicInt {
    std::atomic<int> value{0};
public:
    BattleAtomicInt() = default;
    BattleAtomicInt(const BattleAtomicInt& other) : value(other.value.load(std::memory_order_relaxed)) {}
    BattleAtomicInt& operator=(const BattleAtomicInt& other) {
        value.store(other.value.load(std::memory_order_relaxed), std::memory_order_relaxed);
        return *this;
    }
    BattleAtomicInt& operator=(int newValue) {
        value.store(newValue, std::memory_order_relaxed);
        return *this;
    }
    BattleAtomicInt& operator+=(int delta) {
        value.fetch_add(delta, std::memory_order_relaxed);
        return *this;
    }
    int fetch_add(int delta, std::memory_order order = std::memory_order_seq_cst) {
        return value.fetch_add(delta, order);
    }
    int load(std::memory_order order = std::memory_order_seq_cst) const {
        return value.load(order);
    }
    operator int() const {
        return value.load(std::memory_order_relaxed);
    }
};

template <class Key>
class ReusableHashSet : public absl::flat_hash_set<Key> {
    using Base = absl::flat_hash_set<Key>;
public:
    void clear() {
        this->erase(this->begin(), this->end());
    }
};
