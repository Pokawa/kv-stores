#ifndef ORDERED_MAP_RBTREE_NONE_NODE_H
#define ORDERED_MAP_RBTREE_NONE_NODE_H

#include "enum.h"

namespace map::rbtree::none {

    template<class key_t, class value_t>
    struct node {
        const key_t key;
        value_t value;

        Color color;
        node *left;
        node *right;
        node *parent = nullptr;

        node(const key_t &key, const value_t &value) : key(key), value(value), color(Color::RED),
                                                       left(nullptr), right(nullptr) {
        }

        node() : key(), color(Color::BLACK), left(nullptr), right(nullptr) {}

        ~node() {
            delete left;
            delete right;
        }

        Direction compare_key(const key_t &compared_key) {
            return compared_key < key ? Direction::LEFT : Direction::RIGHT;
        }

        Direction get_direction() {
            return parent->left == this ? Direction::LEFT : Direction::RIGHT;
        }

        node *get_child(Direction direction) {
            return direction == Direction::LEFT ? left : right;
        }

        void set_child(Direction direction, node *child) {
            if (child != nullptr) child->parent = this;
            if (direction == Direction::LEFT) {
                left = child;
                return;
            }
            if (direction == Direction::RIGHT) {
                right = child;
                return;
            }
        }

        void swap_child(node *old_child, node *new_child) {
            set_child(old_child->get_direction(), new_child);
        }

        void add_child(node *child) {
            set_child(compare_key(child->key), child);
        }

        node *get_grandparent() {
            return parent->parent;
        }

        node *get_sibling() {
            auto direction = !get_direction();
            return parent->get_child(direction);
        }

        node *get_close() {
            auto direction = get_direction();
            auto *sibling = get_sibling();
            return sibling != nullptr ? sibling->get_child(direction) : nullptr;
        }

        node *get_distant() {
            auto direction = !get_direction();
            auto *sibling = get_sibling();
            return sibling != nullptr ? sibling->get_child(direction) : nullptr;
        }

        static Color null_color(node *target) { return target != nullptr ? target->color : Color::BLACK; }

        static void null_set_color(node *target, Color new_color) { if (target != nullptr) target->color = new_color; }
    };

}

#endif //ORDERED_MAP_RBTREE_NONE_NODE_H
