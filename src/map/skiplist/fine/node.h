#ifndef ORDERED_MAP_SKIPLIST_FINE_NODE_H
#define ORDERED_MAP_SKIPLIST_FINE_NODE_H

#include <memory>
#include <malloc.h>
#include <algorithm>
#include "sequence_lock.h"

namespace map::skiplist::fine {

    template<class key_t, class value_t>
    struct node : public sequence_lock {
        typedef int height_t;
        const key_t key;
        value_t value;
        const height_t height;
        node *next[1];

        node(const key_t &key, const value_t &value, height_t height) : key(key), value(value), height(height) {}

        static node* new_node(const key_t &key, const value_t &value, height_t height) {
            auto *memory =  malloc(sizeof(node) + sizeof(node*) * (height - 1));
            auto *object = new (memory) node(key, value, height);
            std::fill(object->next, object->next + height, nullptr);
            return object;
        }

        static node* new_node(height_t height) {
            return new_node({}, {}, height);
        }
    };

}

#endif //ORDERED_MAP_SKIPLIST_FINE_NODE_H
