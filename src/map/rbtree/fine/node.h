#ifndef ORDERED_MAP_RBTREE_FINE_NODE_H
#define ORDERED_MAP_RBTREE_FINE_NODE_H

#include <optional>

#include "ovl.h"
#include "enum.h"

namespace map::rbtree::fine {

    template<class key_t, class value_t>
    class node : public ovl {
    public:
        std::atomic<node *> parent;
        std::atomic<node *> right;
        std::atomic<node *> left;

        std::atomic<Color> color;
        const key_t key;
        std::atomic<bool> has_value;
        std::atomic<value_t> value;

    public:
        node(node *parent_, Color color_, const key_t &key_, const value_t &value_) : ovl(0), parent(parent_),
                                                                                      right(nullptr), left(nullptr),
                                                                                      color(color_), key(key_),
                                                                                      value(value_), has_value(true) {}

        node() : ovl(0), parent(nullptr), right(nullptr), left(nullptr), color(Color::BLACK), key(), value(), has_value(
                false) {}

        [[nodiscard]] static node *pick_existing(node *left, node *right) {
            return left != nullptr ? left : right;
        }

        [[nodiscard]] Direction compare_key(const key_t &key_) {
            return key_ > key ? Direction::RIGHT : Direction::LEFT;
        }

        [[nodiscard]]  node *get_child(Direction dir) const {
            return dir == Direction::LEFT ? left : right;
        }

        [[nodiscard]]  node *get_sibling(Direction dir) const {
            return dir == Direction::LEFT ? right : left;
        }

        [[nodiscard]] static Color safe_get_color(const node *node_) {
            return node_ == nullptr ? Color::BLACK : node_->color.load();
        }

        void set_child(Direction dir, node *child) {
            if (dir == Direction::LEFT)
                left = child;
            else
                right = child;
        }

        void swap_child(node *old_child, node *new_child) {
            if (left == old_child)
                left = new_child;
            else
                right = new_child;
        }

        [[nodiscard]] std::optional<value_t> get_value() const {
            return has_value.load() ? std::make_optional(value.load()) : std::nullopt;
        }

        [[nodiscard]] bool is_routing() const {
            return not has_value.load();
        }

        std::optional<value_t> update_value(const std::optional<value_t> &new_value) {
            if (not new_value.has_value())
                return has_value.exchange(false) ? std::make_optional(value.load()) : std::nullopt;
            return has_value.exchange(true) ? std::make_optional(value.exchange(new_value.value())) : std::nullopt;;
        }
    };
}

#endif //ORDERED_MAP_RBTREE_FINE_NODE_H
