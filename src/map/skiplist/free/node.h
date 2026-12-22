#ifndef ORDERED_MAP_SKIPLIST_FREE_NODE_H
#define ORDERED_MAP_SKIPLIST_FREE_NODE_H

#include <memory>
#include <malloc.h>
#include <algorithm>
#include <atomic>
#include <optional>

namespace map::skiplist::free {

    template<class key_t, class value_t>
    struct node {
        typedef int height_t;
        const key_t key;
        std::atomic<bool> has_value;
        std::atomic<value_t> value;
        height_t height;
        std::atomic<node *> next[1];

        node(const key_t &key, const value_t &value, height_t height) : key(key), value(value),
                                                                        height(height) {}

        static node *new_node(const key_t &key, const value_t &value, height_t height) {
            auto *memory = malloc(sizeof(node) + sizeof(std::atomic<node *>) * (height - 1));
            auto *object = new(memory) node(key, value, height);
            std::fill(object->next, object->next + height, nullptr);
            return object;
        }

        static node *new_node(height_t height) {
            return new_node({}, {}, height);
        }

        node *get_next(height_t level) {
            auto* next_ptr = next[level].load();
            return next_ptr;
        }

        void set_next(height_t level, node *new_ptr) {
            next[level].store(new_ptr);
        }

        bool cas_next(height_t level, node *old_ptr, node *new_ptr) {
            return next[level].compare_exchange_strong(old_ptr, new_ptr);
        }

        std::optional<value_t> get_value() {
            return has_value.load() ? std::make_optional(value.load()) : std::nullopt;
        }

        std::optional<value_t> update_value(const value_t &update_value) {
            return has_value.load() ? std::make_optional(value.exchange(update_value)) : std::nullopt;
        }

        std::optional<value_t> remove_value() {
            return has_value.exchange(false) ? std::make_optional(value.load()) : std::nullopt;
        }

        void mark_node() {
            for (auto level = height - 1; level >= 0; --level) {
                auto *next_ptr = get_next(level);
                while (!is_marked(next_ptr)) {
                    cas_next(level, next_ptr, mark(next_ptr));
                    next_ptr = get_next(level);
                }
            }
        }

        static inline bool is_marked(node *address) {
            return reinterpret_cast<node *>(reinterpret_cast<std::size_t>(address) & 0x1);
        }

        static inline node *mark(node *address) {
            return reinterpret_cast<node *>(reinterpret_cast<std::size_t>(address) | 0x1);
        }

        static inline node *unmark(node *address) {
            return reinterpret_cast<node *>(reinterpret_cast<std::size_t>(address) & ~0x1);
        }
    };

}

#endif //ORDERED_MAP_SKIPLIST_FREE_NODE_H
