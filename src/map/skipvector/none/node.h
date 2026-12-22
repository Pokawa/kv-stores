#pragma once

#include <optional>
#include <variant>

#include "vector_map.h"

namespace map::skipvector::none {

    template<class key_t, class value_t, std::size_t vector_size, template<class, class, std::size_t> class vector_map>
    class node {
    private:
        bool orphan;
        node *next;
        vector_map<key_t, value_t, vector_size> map;

    public:
        explicit node(bool is_orphan = false, node *next = nullptr) : orphan(is_orphan), next(next) {}

        // next related
        [[nodiscard]] node *get_next() const { return next; }

        [[nodiscard]] bool is_empty() const { return map.size() == 0; }

        [[nodiscard]] std::size_t size() const { return map.size(); }

        [[nodiscard]] bool is_orphan() const { return orphan; }

        void make_orphan() { orphan = true; }

        [[nodiscard]] bool contains(const key_t &key) const { return map.contains(key); }

        [[nodiscard]] bool minimal_is_bigger(const key_t &key) const { return map.get_minimal() > key; }

        [[nodiscard]] bool maximal_is_smaller(const key_t &key) const { return map.get_maximal() < key; }

        [[nodiscard]] bool minimal_is_equal(const key_t &key) const { return not is_empty() and map.get_minimal() == key; }

        // data related
        [[nodiscard]] bool can_insert(const key_t &key) const { return map.size() < vector_size or contains(key); }

        [[nodiscard]] std::optional<value_t> read(const key_t &key) const { return map.get(key); }

        [[nodiscard]] value_t get_closest(const key_t &key) const { return map.get_closest(key); }

        [[nodiscard]] std::optional<value_t> update(const key_t &key, const value_t &value) {
            return map.put(key, value);
        }

        std::optional<value_t> insert_here(const key_t &key, const value_t &value) {
            if (can_insert(key))
                return map.put(key, value);

            next = new node(true, next);
            if (map.get_minimal() > key) {
                // full first curr_node case
                map.move_to(next->map, map.get_minimal());
                map.put(key, value);
            } else {
                // standard case
                next->map.put(key, value);
                map.move_to(next->map, key);
            }
            return std::nullopt;
        }

        node *insert_next(const key_t &key, const value_t &value) {
            next = new node(false, next);
            next->map.put(key, value);
            map.move_to(next->map, key);
            return next;
        }

        std::optional<value_t> remove(const key_t &key) { return map.remove(key); }

        // merge related
        [[nodiscard]] bool can_merge(node* next_node) {
            auto next_size = next_node->map.size();
            return next_size == 0 or next_size + map.size() <= vector_size * 0.66;
        }

        void merge(node* next_node) {
            if (not next_node->is_empty())
                next_node->map.move_to(map);
            next = next_node->next;
            next_node->next = nullptr;
        }
    };

}