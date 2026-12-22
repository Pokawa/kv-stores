#ifndef ORDERED_MAP_SKIPLIST_NONE_NODE_H
#define ORDERED_MAP_SKIPLIST_NONE_NODE_H

#include <memory>
#include <algorithm>
#include <vector>

namespace map::skiplist::none {

    template<class key_t, class value_t>
    struct node {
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
    };

}

#endif //ORDERED_MAP_SKIPLIST_NONE_NODE_H
