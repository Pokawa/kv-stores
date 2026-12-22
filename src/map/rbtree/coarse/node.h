#ifndef ORDERED_MAP_RBTREE_COARSE_NODE_H
#define ORDERED_MAP_RBTREE_COARSE_NODE_H

#include <shared_mutex>
#include <vector>

#include "enum.h"

namespace map::rbtree::coarse {

    template<class key_t, class value_t>
    struct node : public std::shared_mutex {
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

        static void null_lock(node *target) { if (target != nullptr) target->lock(); }

        static void null_lock(node *target, std::vector<node *> &locked) {
            if (target != nullptr) {
                target->lock();
                locked.push_back(target);
            }
        }

        static void null_unlock(node *target) { if (target != nullptr) target->unlock(); }

        static void null_lock_shared(node *target) { if (target != nullptr) target->lock_shared(); }

        static void null_unlock_shared(node *target) { if (target != nullptr) target->unlock_shared(); }
    };

}

#endif //ORDERED_MAP_RBTREE_COARSE_NODE_H
