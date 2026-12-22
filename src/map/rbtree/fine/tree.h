#ifndef ORDERED_MAP_RBTREE_FINE_TREE_H
#define ORDERED_MAP_RBTREE_FINE_TREE_H

#include <memory/epochgc/garbage_collector.hpp>
#include <memory/epochgc/reader_guard.hpp>

#include "node.h"
#include "map/imap.h"

namespace map::rbtree::fine {

    template<class key_t, class value_t>
    class tree : public imap<key_t, value_t> {
    public:
        typedef node<key_t, value_t> node_t;
        typedef ovl::version_t version_t;

    private:
        node_t *root_handle;
        memory::epochgc::garbage_collector<node_t> garbage_collector;

        struct status_t {
            Status status;
            std::optional<value_t> value;
        };

    public:
        tree() : root_handle(new node_t()) {}

        ~tree() override {
            delete_tree(root_handle);
            garbage_collector.flush();
        }


        std::optional<value_t> get(const key_t &get_key) override {
            memory::epochgc::reader_guard guard;
            while (true) {
                node_t *node = root_handle->left;
                if (node == nullptr) {
                    return std::nullopt;
                }
                const version_t original_version = node->version;
                if (get_key == node->key) {
                    return node->get_value();
                }

                if (node->is_shrinking_or_unlinked()) {
                    node->wait_until_change_completed(node->version);
                } else if (node == root_handle->left) {
                    const auto result = attempt_get(get_key, node, original_version);
                    if (result.status != Status::RETRY)
                        return result.value;
                }
            }
        }

        status_t
        attempt_get(const key_t &get_key, node_t *current_node, const version_t &original_version) {
            while (true) {
                auto dir = current_node->compare_key(get_key);
                node_t *child = current_node->get_child(dir);
                if (child == nullptr) {
                    if (current_node->has_shrunk_or_unlinked(original_version)) {
                        return {Status::RETRY, std::nullopt};
                    }
                    return {Status::NOTFOUND, std::nullopt};
                } else {
                    if (child->key == get_key) {
                        return {Status::SUCCESS, child->get_value()};
                    }

                    const version_t child_version = child->version;
                    if (child->is_shrinking_or_unlinked()) {
                        child->wait_until_change_completed(child->version);

                        if (current_node->has_shrunk_or_unlinked(original_version)) {
                            return {Status::RETRY, std::nullopt};
                        }
                    } else if (child != current_node->get_child(dir)) {
                        if (current_node->has_shrunk_or_unlinked(original_version)) {
                            return {Status::RETRY, std::nullopt};
                        }
                    } else {
                        if (current_node->has_shrunk_or_unlinked(original_version)) {
                            return {Status::RETRY, std::nullopt};
                        }
                        const auto result = attempt_get(get_key, child, child_version);
                        if (result.status != Status::RETRY)
                            return result;
                    }
                }
            }
        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            return update(remove_key, std::nullopt);
        }

        std::optional<value_t> put(const key_t &put_key, const value_t &put_value) override {
            return update(put_key, put_value);
        }

        std::optional<value_t> update(const key_t &put_key, const std::optional<value_t> &put_value) {
            memory::epochgc::reader_guard guard;
            while (true) {
                node_t *node = root_handle->left;
                if (node == nullptr) {
                    if (not put_value.has_value() or attempt_insert_into_empty(put_key, put_value.value())) {
                        return std::nullopt;
                    }
                } else {
                    const version_t original_version = node->version;
                    if (ovl::is_shrinking_or_unlinked(original_version)) {
                        node->wait_until_change_completed(original_version);
                    } else if (node == root_handle->left) {
                        const auto result = attempt_update(put_key, put_value, node,
                                                           original_version);
                        if (result.status != Status::RETRY)
                            return result.value;
                    }
                }
            }
        }

        status_t
        attempt_update(const key_t &put_key, const std::optional<value_t> &put_value, node_t *node,
                       const version_t &original_version) {
            if (node->key == put_key) {
                return attempt_update_node(put_value, node);
            }
            const auto dir = node->compare_key(put_key);
            while (true) {
                node_t *child = node->get_child(dir);
                if (node->has_shrunk_or_unlinked(original_version))
                    return {Status::RETRY, std::nullopt};

                if (child == nullptr) {
                    if (not put_value.has_value()) {
                        return {Status::SUCCESS, std::nullopt};
                    }

                    bool success = false;
                    {
                        std::lock_guard node_lock{*node};
                        if (node->has_shrunk_or_unlinked(original_version))
                            return {Status::RETRY, std::nullopt};

                        if (node->get_child(dir) == nullptr) {
                            auto *new_node = new node_t(node, Color::RED, put_key, put_value.value());
                            node->set_child(dir, new_node);
                            success = true;
                        }
                    }
                    if (success) {
                        fix_color_and_rebalance(node);
                        return {Status::SUCCESS, std::nullopt};
                    }
                } else {
                    const version_t child_version = child->version;
                    if (ovl::is_changing(child_version)) {
                        child->wait_until_change_completed(child_version);
                    } else if (node->get_child(dir) == child) {
                        if (node->has_shrunk_or_unlinked(original_version))
                            return {Status::RETRY, std::nullopt};
                        const auto result = attempt_update(put_key, put_value, child, child_version);
                        if (result.status != Status::RETRY)
                            return result;
                    }
                }
            }
        }

        [[nodiscard]] std::size_t size() const {
            return size(root_handle->left);
        }

        [[nodiscard]] std::size_t garbage_size() {
            return garbage_collector.size();
        }

    private:
        Condition check_node_condition(const node_t *node, bool unlink_possible) {
            node_t *left_child = node->left;
            node_t *right_child = node->right;

            if (unlink_possible and (node->is_routing() and (left_child == nullptr or right_child == nullptr))) {
                return Condition::UNLINK_REQUIRED;
            }

            auto node_color = node_t::safe_get_color(node);
            auto left_color = node_t::safe_get_color(left_child);
            auto right_color = node_t::safe_get_color(right_child);
            if (node_color != Color::RED)
                return Condition::NOTHING_REQUIRED;
            else if (left_color == Color::RED or right_color == Color::RED)
                return Condition::REBALANCE_REQUIRED;
            else
                return Condition::PARENT_CHECK;
        }

        bool attempt_remove_route_node(node_t *node) {
            remove_node(node);
            return node->is_unlinked();
        }

        void fix_color_and_rebalance(node_t *node) {
            while (node != nullptr and node->parent != nullptr) {
                auto condition = check_node_condition(node, true);

                if (condition == Condition::UNLINK_REQUIRED) {
                    if (attempt_remove_route_node(node)) {
                        return;
                    }
                    condition = check_node_condition(node, false);
                }

                if (condition == Condition::NOTHING_REQUIRED or node->is_unlinked()) {
                    return;
                }

                if (condition == Condition::REBALANCE_REQUIRED) {
                    node = rotate_or_push_red(node);
                }

                if (condition == Condition::PARENT_CHECK) {
                    if (node->parent == root_handle) {
                        std::lock_guard root_lock{*root_handle};
                        std::lock_guard node_lock{*node};
                        if (node->parent == root_handle and not node->is_unlinked()) {
                            node->color = Color::BLACK;
                            return;
                        } else {
                            node = node->parent;
                        }
                    } else {
                        std::lock_guard node_lock{*node};
                        auto left_color = node_t::safe_get_color(node->left);
                        auto right_color = node_t::safe_get_color(node->right);
                        if (node->color == Color::RED and (left_color == Color::RED or right_color == Color::RED)) {
                            continue;
                        }

                        if (node->parent == root_handle) {
                            continue;
                        } else {
                            node = node->parent;
                        }
                    }
                }
            }
        }

        node_t *rotate_or_push_red(node_t *node) {
            node_t *parent = node->parent;
            node_t *grand = parent->parent;

            if (grand == nullptr) {
                std::lock_guard parent_lock{*parent};
                if (node->parent == parent) {
                    std::lock_guard node_lock{*node};
                    if (parent == root_handle and not node->is_unlinked()) {
                        node->color = Color::BLACK;
                        return nullptr;
                    }
                    return node;
                }
                return node;
            }

            if (node_t::safe_get_color(parent) == Color::RED) {
                fix_color_and_rebalance(parent);
                return node;
            }

            std::lock_guard grand_lock{*grand};
            if (not grand->is_unlinked() and parent->parent == grand) {
                std::lock_guard parent_lock{*parent};
                if (not parent->is_unlinked() and node->parent == parent) {
                    auto node_color = node_t::safe_get_color(node);
                    auto parent_color = node_t::safe_get_color(parent);
                    if (node_color != Color::RED or parent_color == Color::RED) {
                        return node;
                    }

                    node_t *parent_left = parent->left;
                    node_t *parent_right = parent->right;
                    if (node_t::safe_get_color(parent_left) == Color::RED and
                        node_t::safe_get_color(parent_right) == Color::RED) {
                        parent_left->color = Color::BLACK;
                        parent_right->color = Color::BLACK;
                        switch (parent_color) {
                            case Color::DOUBLE_BLACK:
                                parent->color = Color::BLACK;
                                return node;
                            case Color::BLACK:
                                parent->color = Color::RED;
                                return grand != root_handle ? grand : parent;
                            case Color::RED:
                                return node;
                        }
                    }
                    return rebalance_nl(grand, parent, node);
                }
            }
            return node;
        }

        node_t *rebalance_nl(node_t *grand, node_t *parent, node_t *node) {
            if (parent->left == node)
                return rebalance_to_right(grand, parent, node);

            if (parent->right == node)
                return rebalance_to_left(grand, parent, node);

            // task failed successfully, retrying
            return node;
        }

        node_t *rebalance_to_left(node_t *grand, node_t *parent, node_t *node) {
            std::lock_guard node_lock{*node};
            node_t *left_child = node->left;
            node_t *right_child = node->right;

            auto left_color = node_t::safe_get_color(left_child);
            auto right_color = node_t::safe_get_color(right_child);
            Color parent_color = parent->color;

            if (left_color != Color::RED and right_color != Color::RED) {
                return node;
            }

            if (left_color == Color::RED and right_color == Color::RED) {
                rotate_left_nl(grand, parent, node, left_child);
                if (parent_color == Color::DOUBLE_BLACK) {
                    node->color = Color::BLACK;
                    right_child->color = Color::BLACK;
                    parent->color = Color::BLACK;
                    return parent;
                }
                right_child->color = Color::BLACK;
                return grand != root_handle ? grand : node;
            }

            // single rotation
            if (right_color == Color::RED) {
                rotate_left_nl(grand, parent, node, left_child);
                if (parent_color == Color::DOUBLE_BLACK) {
                    node->color = Color::BLACK;
                    right_child->color = Color::BLACK;
                    parent->color = Color::BLACK;
                } else {
                    node->color = Color::BLACK;
                    parent->color = Color::RED;
                }
                return parent;
            }

            // at last double rotation will do
            std::lock_guard left_child_lock{*left_child};
            rotate_left_over_right_nl(grand, parent, node, left_child);
            if (parent_color == Color::DOUBLE_BLACK) {
                left_child->color = Color::BLACK;
                node->color = Color::BLACK;
                parent->color = Color::BLACK;
                return parent;
            }

            if (left_color == Color::RED or right_color == Color::RED) {
                node->color = Color::BLACK;
                return grand != root_handle ? grand : left_child;
            }

            left_child->color = Color::BLACK;
            parent->color = Color::RED;
            return parent;
        }

        node_t *rebalance_to_right(node_t *grand, node_t *parent, node_t *node) {
            std::lock_guard node_lock{*node};
            node_t *left_child = node->left;
            node_t *right_child = node->right;

            auto left_color = node_t::safe_get_color(left_child);
            auto right_color = node_t::safe_get_color(right_child);
            Color parent_color = parent->color;

            if (left_color != Color::RED and right_color != Color::RED) {
                return node;
            }

            if (left_color == Color::RED and right_color == Color::RED) {
                rotate_right_nl(grand, parent, node, right_child);
                if (parent_color == Color::DOUBLE_BLACK) {
                    node->color = Color::BLACK;
                    left_child->color = Color::BLACK;
                    parent->color = Color::BLACK;
                    return parent;
                }
                left_child->color = Color::BLACK;
                return grand != root_handle ? grand : node;
            }

            // single rotation
            if (left_color == Color::RED) {
                rotate_right_nl(grand, parent, node, right_child);
                if (parent_color == Color::DOUBLE_BLACK) {
                    node->color = Color::BLACK;
                    left_child->color = Color::BLACK;
                    parent->color = Color::BLACK;
                } else {
                    node->color = Color::BLACK;
                    parent->color = Color::RED;
                }
                return parent;
            }

            // at last double rotation will do
            std::lock_guard right_child_lock{*right_child};
            rotate_right_over_left_nl(grand, parent, node, right_child);
            if (parent_color == Color::DOUBLE_BLACK) {
                right_child->color = Color::BLACK;
                node->color = Color::BLACK;
                parent->color = Color::BLACK;
                return parent;
            }

            if (left_color == Color::RED or right_color == Color::RED) {
                node->color = Color::BLACK;
                return grand != root_handle ? grand : left_child;
            }

            right_child->color = Color::BLACK;
            parent->color = Color::RED;
            return parent;
        }

        bool attempt_insert_into_empty(const key_t &insert_key, const value_t &insert_value) {
            std::lock_guard root_lock{*root_handle};
            if (root_handle->left == nullptr) {
                root_handle->left = new node_t(root_handle, Color::BLACK, insert_key, insert_value);
                return true;
            }
            return false;
        }

        status_t attempt_update_node(const std::optional<value_t> &update_value, node_t *node) {
            if (not update_value.has_value()) {
                if (node->is_routing()) {
                    return {Status::SUCCESS, std::nullopt};
                }
                std::optional<value_t> old_value;
                {
                    std::lock_guard node_lock{*node};
                    if (node->is_unlinked())
                        return {Status::RETRY, std::nullopt};
                    old_value = node->update_value(std::nullopt);
                }
                if (node->left == nullptr or node->right == nullptr) {
                    remove_node(node);
                }
                return {Status::SUCCESS, old_value};
            }
            std::lock_guard node_lock{*node};
            if (node->is_unlinked())
                return {Status::RETRY, std::nullopt};
            auto old_value = node->update_value(update_value);
            return {Status::SUCCESS, old_value};
        }

        void remove_node(node_t *node) {
            while ((node->left == nullptr or node->right == nullptr) and node->is_routing() and
                   not node->is_unlinked()) {
                switch (node->color) {
                    case Color::RED:
                        if (attempt_remove_red_node(node))
                            return;
                        break;
                    case Color::BLACK:
                        if (attempt_remove_black_node(node))
                            return;
                        break;
                    case Color::DOUBLE_BLACK:
                        return;
                }
            }
        }

        bool attempt_remove_red_node(node_t *node) {
            node_t *parent = node->parent;
            node_t *damaged{nullptr};
            {
                std::lock_guard parent_lock{*parent};
                if (node->parent != parent or parent->is_unlinked())
                    return false;

                std::lock_guard node_lock{*node};
                if (node->is_unlinked() or not node->is_routing() or (node->left != nullptr and node->right != nullptr))
                    return false;

                if (node->color == Color::RED)
                    damaged = remove_red_node(parent, node);
                else
                    return false;
            }
            fix_color_and_rebalance(damaged);
            return true;
        }

        // parent and node are locked
        node_t *remove_red_node(node_t *parent, node_t *node) {
            if (node->left == nullptr and node->right == nullptr) {
                remove_childless_node(parent, node);
                return parent;
            }
            node_t *child = node_t::pick_existing(node->left, node->right);
            parent->swap_child(node, child);
            child->parent = parent;
            node->set_unlinked();
            garbage_collector.retire(node);
            return child;
        }

        bool attempt_remove_root(node_t *node, node_t *parent) {
            std::lock_guard parent_lock{*parent};
            std::lock_guard node_lock{*node};
            if (not node->is_routing() or node->is_unlinked()) {
                return false;
            }
            if (node->left != nullptr and node->right != nullptr) {
                return false;
            }
            if (node->parent != parent or node->parent != root_handle) {
                return false;
            }
            remove_root(node, parent);
            return true;
        }

        void remove_root(node_t *root_node, node_t *parent) {
            node_t *left_child = root_node->left;
            node_t *right_child = root_node->right;
            if (root_node->color != Color::BLACK) {
                root_node->color = Color::BLACK;
            }
            if (left_child == nullptr and right_child == nullptr) {
                remove_childless_node(parent, root_node);
            } else {
                node_t *splice = left_child != nullptr ? left_child : right_child;
                parent->left = splice;
                splice->parent = parent;
                splice->color = Color::BLACK;
                root_node->set_unlinked();
                garbage_collector.retire(root_node);
            }
        }

        bool attempt_remove_black_node(node_t *node) {
            node_t *parent = node->parent;
            if (parent == nullptr)
                return false;
            node_t *grand = parent->parent;
            if (grand == nullptr)
                return attempt_remove_root(node, parent);
            if (node->left == nullptr and node->right == nullptr)
                return attempt_remove_black_leaf(node, parent, grand);
            if (node->left == nullptr or node->right == nullptr)
                return attempt_splice_black_node(parent, node);
            return false;
        }


        // always returns false (?!)
        bool attempt_splice_black_node(node_t *parent, node_t *node) {
            node_t *damaged{nullptr};
            {
                std::lock_guard parent_lock{*parent};
                if (node->parent != parent or parent->is_unlinked())
                    return false;

                std::lock_guard node_guard{*node};
                Color node_color = node->color;
                if (not node->is_routing() or node_color == Color::DOUBLE_BLACK or node->is_unlinked())
                    return false;

                node_t *left_child = node->left;
                node_t *right_child = node->right;
                if ((left_child == nullptr and right_child == nullptr) or
                    (left_child != nullptr and right_child != nullptr))
                    return false;

                if (node_color == Color::RED) {
                    damaged = remove_red_node(parent, node);
                } else {
                    damaged = node_t::pick_existing(left_child, right_child);
                    splice_black_node(parent, node);
                }
            }
            fix_color_and_rebalance(damaged);
            return false;
        }

        void splice_black_node(node_t *parent, node_t *node) {
            node_t *child = node_t::pick_existing(node->left, node->right);
            parent->swap_child(node, child);
            child->parent = parent;
            child->color = Color::BLACK;
            node->set_unlinked();
            garbage_collector.retire(node);
        }

        bool attempt_remove_black_leaf(node_t *node, node_t *parent, node_t *grand) {
            node_t *damaged{nullptr};
            node_t *double_black_node{nullptr};

            {
                std::lock_guard grand_lock{*grand};
                if (parent->parent != grand or grand->is_unlinked())
                    return false;

                std::lock_guard parent_lock{*parent};
                if (node->parent != parent or parent->is_unlinked())
                    return false;

                std::lock_guard node_lock{*node};
                Color node_color = node->color;
                node_t *left_child = node->left;
                node_t *right_child = node->right;

                if (not node->is_routing() or node_color == Color::DOUBLE_BLACK or node->is_unlinked())
                    return false;

                if (left_child != nullptr and right_child != nullptr)
                    return false;

                if (node_color == Color::RED) {
                    damaged = remove_red_node(parent, node);
                } else if (left_child != nullptr or right_child != nullptr) {
                    splice_black_node(parent, node);
                    damaged = node_t::pick_existing(left_child, right_child);
                } else {
                    auto node_direction = parent->left == node ? Direction::LEFT : Direction::RIGHT;
                    node_t *sibling = parent->get_sibling(node_direction);
                    if (sibling == nullptr)
                        return false;

                    std::lock_guard sibling_lock{*sibling};
                    node_t *sibling_left = sibling->left;
                    node_t *sibling_right = sibling->right;

                    std::optional<std::pair<node_t *, node_t *>> result{std::nullopt};
                    if (sibling->color == Color::RED)
                        result = resolve_red_sibling(grand, parent, sibling, sibling_left, sibling_right,
                                                     node_direction);
                    else
                        result = resolve_black_node(grand, parent, sibling, node_direction);
                    if (not result.has_value())
                        return false;
                    std::tie(damaged, double_black_node) = result.value();
                    remove_childless_node(parent, node);
                }
            }
            fix_color_and_rebalance(damaged);
            correct_black_count(double_black_node);
            return true;
        }

        std::optional<std::pair<node_t *, node_t *>>
        resolve_red_sibling(node_t *grand, node_t *parent, node_t *sibling, node_t *sibling_left, node_t *sibling_right,
                            Direction node_direction) {
            node_t *new_sibling = sibling->get_child(node_direction);
            if (new_sibling->color == Color::RED)
                return std::nullopt;

            std::lock_guard new_sibling_lock{*new_sibling};
            if (not case1(grand, parent, sibling, sibling_left, sibling_right, node_direction))
                return std::nullopt;

            return resolve_black_node(sibling, parent, new_sibling, node_direction);
        }

        std::optional<std::pair<node_t *, node_t *>>
        resolve_black_node(node_t *grand, node_t *parent, node_t *sibling, Direction node_direction) {
            node_t *double_black_node{nullptr};
            node_t *damaged{nullptr};

            node_t *sibling_left = sibling->left;
            node_t *sibling_right = sibling->right;

            Color parent_color = parent->color;
            auto sibling_left_color = node_t::safe_get_color(sibling_left);
            auto sibling_right_color = node_t::safe_get_color(sibling_right);

            if (sibling->color == Color::DOUBLE_BLACK) {
                if (parent_color != Color::DOUBLE_BLACK) {
                    sibling->color = Color::BLACK;
                    if (parent_color == Color::RED) {
                        parent->color = Color::BLACK;
                        damaged = parent;
                    } else {
                        parent->color = Color::DOUBLE_BLACK;
                        damaged = sibling;
                        double_black_node = parent;
                    }

                } else {
                    return std::nullopt;
                }
            } else if (sibling_left_color != Color::RED and sibling_right_color != Color::RED) {
                if (parent_color != Color::DOUBLE_BLACK) {
                    sibling->color = Color::RED;
                    if (parent_color == Color::BLACK) {
                        parent->color = Color::DOUBLE_BLACK;
                        double_black_node = parent;
                    } else {
                        parent->color = Color::BLACK;
                    }

                    if (sibling->is_routing() and sibling_left == nullptr and sibling_right == nullptr) {
                        remove_childless_node(parent, sibling);
                        damaged = parent;
                    } else {
                        damaged = sibling;
                    }
                } else {
                    return std::nullopt;
                }
            } else {
                double_black_node = rebalance_sibling(grand, parent, sibling, sibling_left, sibling_right,
                                                      node_direction);
                damaged = sibling;
            }

            return std::make_pair(damaged, double_black_node);
        }

        bool case1(node_t *grand, node_t *parent, node_t *sibling, node_t *sibling_left, node_t *sibling_right,
                   Direction node_direction) {
            Color parent_color = parent->color;
            auto sibling_left_color = node_t::safe_get_color(sibling_left);
            auto sibling_right_color = node_t::safe_get_color(sibling_right);

            if (node_direction == Direction::LEFT) {
                if (sibling_left_color == Color::RED)
                    return false;
                if (parent_color == Color::RED)
                    return false;
                if (parent_color == Color::DOUBLE_BLACK) {
                    if (sibling_right_color == Color::BLACK)
                        return false;
                    parent->color = Color::BLACK;
                    sibling_right->color = Color::BLACK;
                } else {
                    parent->color = Color::RED;
                }
                sibling->color = Color::BLACK;
                rotate_left_nl(grand, parent, sibling, sibling_left);

            } else {
                if (sibling_right_color == Color::RED)
                    return false;
                if (parent_color == Color::RED)
                    return false;
                if (parent_color == Color::DOUBLE_BLACK) {
                    if (sibling_left_color == Color::BLACK)
                        return false;
                    parent->color = Color::BLACK;
                    sibling_left->color = Color::BLACK;
                } else {
                    parent->color = Color::RED;
                }
                sibling->color = Color::BLACK;
                rotate_right_nl(grand, parent, sibling, sibling_right);
            }
            return true;
        }

        void correct_black_count(node_t *node) {
            while (node != nullptr and not node->is_unlinked()) {
                node_t *parent = node->parent;
                node_t *grand = parent->parent;
                auto node_direction = parent->left == node ? Direction::LEFT : Direction::RIGHT;

                node_t *damaged{nullptr};

                if (parent == root_handle) {
                    std::lock_guard node_lock{*node};
                    if (not node->is_unlinked() and node->parent == root_handle) {
                        node->color = Color::BLACK;
                        return;
                    }
                    continue;
                }

                {
                    std::lock_guard grand_lock{*grand};
                    if (parent->parent != grand or grand->is_unlinked())
                        continue;
                    std::lock_guard parent_lock{*parent};
                    if (node->parent != parent or parent->is_unlinked())
                        continue;
                    std::lock_guard node_lock{*node};
                    if (node->is_unlinked())
                        continue;
                    if (node->color != Color::DOUBLE_BLACK)
                        return;

                    node_t *sibling = parent->get_sibling(node_direction);
                    if (sibling == nullptr) {
                        node->color = Color::BLACK;
                        return;
                    }

                    std::lock_guard sibling_lock{*sibling};

                    node_t *sibling_left = sibling->left;
                    node_t *sibling_right = sibling->right;
                    std::optional<std::pair<node_t *, node_t *>> result;
                    if (sibling->color == Color::RED)
                        result = resolve_red_sibling(grand, parent, sibling, sibling_left, sibling_right,
                                                     node_direction);
                    else
                        result = resolve_black_node(grand, parent, sibling, node_direction);

                    if (not result.has_value())
                        continue;

                    node->color = Color::BLACK;
                    std::tie(damaged, node) = result.value();
                }
                fix_color_and_rebalance(damaged);
            }
        }

        node_t *
        rebalance_sibling(node_t *grand, node_t *parent, node_t *sibling, node_t *sibling_left, node_t *sibling_right,
                          Direction node_direction) {
            if (node_direction == Direction::LEFT) {
                if (node_t::safe_get_color(sibling_right) == Color::RED) {
                    if (parent->color != Color::DOUBLE_BLACK) {
                        sibling->color = parent->color.load();
                        sibling_right->color = Color::BLACK;
                        parent->color = Color::BLACK;
                        rotate_left_nl(grand, parent, sibling, sibling_left);
                        return nullptr;
                    } else {
                        sibling->color = Color::DOUBLE_BLACK;
                        sibling_right->color = Color::BLACK;
                        parent->color = Color::BLACK;
                        rotate_left_nl(grand, parent, sibling, sibling_left);
                        return sibling;
                    }
                } else {
                    std::lock_guard sibling_left_lock{*sibling_left};
                    if (parent->color != Color::DOUBLE_BLACK) {
                        sibling_left->color = parent->color.load();
                        parent->color = Color::BLACK;
                        rotate_left_over_right_nl(grand, parent, sibling, sibling_left);
                        return nullptr;
                    } else {
                        sibling_left->color = Color::DOUBLE_BLACK;
                        parent->color = Color::BLACK;
                        rotate_left_over_right_nl(grand, parent, sibling, sibling_left);
                        return sibling_left;
                    }
                }
            } else {
                if (node_t::safe_get_color(sibling_left) == Color::RED) {
                    if (parent->color != Color::DOUBLE_BLACK) {
                        sibling->color = parent->color.load();
                        sibling_left->color = Color::BLACK;
                        parent->color = Color::BLACK;
                        rotate_right_nl(grand, parent, sibling, sibling_right);
                        return nullptr;
                    } else {
                        sibling->color = Color::DOUBLE_BLACK;
                        sibling_left->color = Color::BLACK;
                        parent->color = Color::BLACK;
                        rotate_right_nl(grand, parent, sibling, sibling_right);
                        return sibling;
                    }
                } else {
                    std::lock_guard sibling_right_lock{*sibling_right};
                    if (parent->color != Color::DOUBLE_BLACK) {
                        sibling_right->color = parent->color.load();
                        parent->color = Color::BLACK;
                        rotate_right_over_left_nl(grand, parent, sibling, sibling_right);
                        return nullptr;
                    } else {
                        sibling_right->color = Color::DOUBLE_BLACK;
                        parent->color = Color::BLACK;
                        rotate_right_over_left_nl(grand, parent, sibling, sibling_right);
                        return sibling_right;
                    }
                }
            }
        }

        void remove_childless_node(node_t *parent, node_t *node) {
            parent->swap_child(node, nullptr);
            node->set_unlinked();
            node->update_value(std::nullopt);
            garbage_collector.retire(node);
        }

        void rotate_right_over_left_nl(node_t *grand, node_t *parent, node_t *node, node_t *child) {
            const version_t parent_version = parent->version;
            const version_t node_version = node->version;
            const version_t child_version = child->version;

            node_t *child_left = child->left;
            node_t *child_right = child->right;

            parent->begin_shrink(parent_version);
            node->begin_shrink(node_version);
            child->begin_grow(child_version);

            parent->left = child_right;
            node->right = child_left;
            child->left = node;
            child->right = parent;
            grand->swap_child(parent, child);

            child->parent = grand;
            node->parent = child;
            parent->parent = child;
            if (child_right != nullptr)
                child_right->parent = parent;
            if (child_left != nullptr)
                child_left->parent = node;

            child->end_grow(child_version);
            node->end_shrink(node_version);
            parent->end_shrink(parent_version);
        }

        void rotate_left_over_right_nl(node_t *grand, node_t *parent, node_t *node, node_t *child) {
            const version_t parent_version = parent->version;
            const version_t node_version = node->version;
            const version_t child_version = child->version;

            node_t *child_left = child->left;
            node_t *child_right = child->right;

            parent->begin_shrink(parent_version);
            node->begin_shrink(node_version);
            child->begin_grow(child_version);

            parent->right = child_left;
            node->left = child_right;
            child->right = node;
            child->left = parent;
            grand->swap_child(parent, child);

            child->parent = grand;
            node->parent = child;
            parent->parent = child;
            if (child_right != nullptr)
                child_right->parent = node;
            if (child_left != nullptr)
                child_left->parent = parent;


            child->end_grow(child_version);
            node->end_shrink(node_version);
            parent->end_shrink(parent_version);
        }

        void rotate_right_nl(node_t *grand, node_t *parent, node_t *node, node_t *child) {
            const version_t parent_version = parent->version;
            const version_t node_version = node->version;

            node->begin_grow(node_version);
            parent->begin_shrink(parent_version);

            parent->left = child;
            node->right = parent;
            grand->swap_child(parent, node);

            node->parent = grand;
            parent->parent = node;
            if (child != nullptr)
                child->parent = parent;

            node->end_grow(node_version);
            parent->end_shrink(parent_version);
        }

        void rotate_left_nl(node_t *grand, node_t *parent, node_t *node, node_t *child) {
            const version_t parent_version = parent->version;
            const version_t node_version = node->version;

            node->begin_grow(node_version);
            parent->begin_shrink(parent_version);

            parent->right = child;
            node->left = parent;
            grand->swap_child(parent, node);

            node->parent = grand;
            parent->parent = node;
            if (child != nullptr)
                child->parent = parent;

            node->end_grow(node_version);
            parent->end_shrink(parent_version);
        }

        [[nodiscard]] std::size_t size(const node_t *node) const {
            return node == nullptr ? 0 : 1 + size(node->left) + size(node->right);
        }

        void delete_tree(node_t *node) {
            if (node == nullptr)
                return;

            delete_tree(node->left);
            delete_tree(node->right);
            delete node;
        }
    };

}


#endif //ORDERED_MAP_RBTREE_FINE_TREE_H
