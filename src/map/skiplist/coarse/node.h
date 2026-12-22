#ifndef ORDERED_MAP_SKIPLIST_COARSE_NODE_H
#define ORDERED_MAP_SKIPLIST_COARSE_NODE_H

#include <memory>
#include <malloc.h>
#include <algorithm>
#include <vector>
#include <shared_mutex>
#include <cstring>

namespace map::skiplist::coarse {

    template<class key_t, class value_t>
    struct node : public std::shared_mutex {
        typedef int height_t;
        key_t key;
        value_t value;
        node *next[1];

        node(const key_t &key, const value_t &value) : key(key), value(value) {}

        static node* new_node(const key_t &key, const value_t &value, height_t height) {
            auto *memory =  malloc(sizeof(node) + sizeof(node*) * (height - 1));
            auto *object = new (memory) node(key, value);
            std::fill(object->next, object->next + height, nullptr);
            return object;
        }

        static node* new_node(height_t height) {
            return new_node({}, {}, height);
        }

        static void null_lock(node *target) { if (target != nullptr) target->lock(); }

        static void null_unlock(node *target) { if (target != nullptr) target->unlock(); }

        static void null_lock_shared(node *target) { if (target != nullptr) target->lock_shared(); }

        static void null_unlock_shared(node *target) { if (target != nullptr) target->unlock_shared(); }
    };

}

#endif //ORDERED_MAP_SKIPLIST_COARSE_NODE_H
