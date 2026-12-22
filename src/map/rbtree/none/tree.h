#ifndef ORDERED_MAP_RBTREE_NONE_TREE_H
#define ORDERED_MAP_RBTREE_NONE_TREE_H

#include <memory>
#include <array>
#include <optional>
#include <string>
#include <iostream>
#include <vector>
#include <shared_mutex>

#include "map/imap.h"
#include "map/rbtree/none/node.h"
#include "map/rbtree/none/enum.h"

namespace map::rbtree::none {

    template<class key_t, class value_t>
    class tree : public imap<key_t, value_t> {
    public:
        typedef node<key_t, value_t> node_t;

    private:
        node_t root;

    public:
        ~tree() override = default;

        [[nodiscard]] std::size_t size() {
            return size(root.left);
        }

        void print() const {
            show_tree(root.left);
        }

        [[nodiscard]] std::optional<value_t> get(const key_t &get_key) override {
            auto *current_node = root.left;
            while (current_node != nullptr and current_node->key != get_key) {
                auto direction = current_node->compare_key(get_key);
                current_node = current_node->get_child(direction);
            }

            if (current_node != nullptr) {
                auto value = current_node->value;
                return value;
            }

            return std::nullopt;
        }

        std::optional<value_t>
        put(const key_t &put_key, const value_t &put_value) override {
            auto *previous_node = &root;
            auto *current_node = root.left;

            while (current_node != nullptr and current_node->key != put_key) {
                previous_node = current_node;
                auto direction = current_node->compare_key(put_key);
                current_node = current_node->get_child(direction);
            }

            if (current_node != nullptr) {
                auto previous_value = current_node->value;
                current_node->value = put_value;
                return previous_value;
            }

            auto *new_node = new node_t(put_key, put_value);
            if (previous_node == &root) {
                new_node->color = Color::BLACK;
                root.set_child(Direction::LEFT, new_node);
                return std::nullopt;
            }

            previous_node->add_child(new_node);
            if (previous_node->parent != &root) {
                fix_insert(new_node);
            }

            return std::nullopt;
        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            auto *current_node = root.left;

            while (current_node != nullptr and current_node->key != remove_key) {
                auto direction = current_node->compare_key(remove_key);
                current_node = current_node->get_child(direction);
            }

            if (current_node == nullptr) {
                return std::nullopt;
            }

            auto *target = current_node;
            auto original_color = target->color;

            node_t null_leaf;
            auto *other = &null_leaf;

            auto *left = target->left;
            auto *right = target->right;

            // both children
            if (left != nullptr and right != nullptr) {
                auto *minimal = minimum(right);
                original_color = minimal->color;

                if (minimal->right != nullptr)
                    other = minimal->right;
                else
                    minimal->set_child(Direction::RIGHT, other);

                if (minimal != right) {
                    transplant(minimal, other);
                    minimal->add_child(right);
                }

                transplant(target, minimal);
                minimal->add_child(left);
                minimal->color = target->color;
            } else {
                // less than 2 children
                if (left != nullptr) other = left;
                if (right != nullptr) other = right;
                transplant(target, other);
            }

            if (original_color == Color::BLACK) {
                fix_delete(other);
            }

            if (null_leaf.parent != nullptr)
                null_leaf.parent->swap_child(&null_leaf, nullptr);

            auto removed_value = target->value;
            target->set_child(Direction::RIGHT, nullptr);
            target->set_child(Direction::LEFT, nullptr);
            delete target;

            return removed_value;
        }

        bool check_tree() {
            // rule 1,3 inherently holds
            // rule 2
            auto *root_node = root.left;
            if (node_t::null_color(root_node) != Color::BLACK) {
                fprintf(stderr, "[ERROR] tree root with non-black color\n");
                return false;
            }

            std::vector<node_t *> nodes;
            if (root_node != nullptr)
                nodes.push_back(root_node);

            while (!nodes.empty()) {
                auto *current_node = nodes.back();
                auto *left_child = current_node->left;
                auto *right_child = current_node->right;

                // sanity rule
                if (left_child != nullptr and left_child->parent != current_node) {
                    fprintf(stderr, "[ERROR] node's child must have node as a parent\n");
                    return false;
                }

                if (right_child != nullptr and right_child->parent != current_node) {
                    fprintf(stderr, "[ERROR] node's child must have node as a parent\n");
                    return false;
                }


                // rule 4
                if (current_node->color == Color::RED) {
                    if (node_t::null_color(left_child) == Color::RED) {
                        fprintf(stderr, "[ERROR] red node's child must be black.\n");
                        return false;
                    }
                    if (node_t::null_color(right_child) == Color::RED) {
                        fprintf(stderr, "[ERROR] red node's child must be black.\n");
                        return false;
                    }
                }

                // rule 5
                if (current_node->color == Color::BLACK) {
                    if (left_child == nullptr and right_child == nullptr) {
                        /* seems good */
                    } else if (left_child == nullptr) {
                        /* right_child must be red and has two leaf children */
                        if (right_child->color != Color::RED) {
                            fprintf(stderr, "[ERROR] rule 5 violated.\n");
                            return false;
                        }
                        if (right_child->left != nullptr || right_child->right != nullptr) {
                            fprintf(stderr,
                                    "[ERROR] rule 5 violated.\n");
                            return false;
                        }
                    } else if (right_child == nullptr) {
                        /* left_child must be red and has two leaf children */
                        if (left_child->color != Color::RED) {
                            fprintf(stderr,
                                    "[ERROR] rule 5 violated.\n");
                            return false;
                        }
                        if (left_child->left != nullptr || left_child->right != nullptr) {
                            fprintf(stderr,
                                    "[ERROR] rule 5 violated.\n");
                            return false;
                        }
                    }
                }

                nodes.pop_back();
                if (left_child != nullptr) {
                    nodes.push_back(left_child);
                }
                if (right_child != nullptr) {
                    nodes.push_back(right_child);
                }
            }

            return check_tree_dfs_util(root.left) != 0;
        }

    private:
        void rotate(node_t *target, Direction direction) {
            auto *child = target->get_child(!direction);
            auto *grandchild = child->get_child(direction);
            target->set_child(!direction, grandchild);

            auto *parent = target->parent;
            parent->swap_child(target, child);
            child->set_child(direction, target);
        }

        void fix_insert(node_t *target) {
            while (target->parent != &root and target->parent->color == Color::RED) {
                auto *parent = target->parent;
                auto *grandparent = parent->parent;
                auto *uncle = parent->get_sibling();

                if (node_t::null_color(uncle) == Color::RED) {
                    uncle->color = Color::BLACK;
                    parent->color = Color::BLACK;
                    grandparent->color = Color::RED;
                    target = grandparent;
                    continue;
                }

                auto parent_direction = parent->get_direction();
                auto target_direction = target->get_direction();
                if (parent_direction != target_direction) {
                    rotate(parent, parent_direction);
                    target = parent;
                }

                target->parent->color = Color::BLACK;
                target->get_grandparent()->color = Color::RED;
                rotate(target->get_grandparent(), !parent_direction);
            }
            if (target->parent == &root)
                target->color = Color::BLACK;
        }

        void fix_delete(node_t *target) {
            while (target->parent != &root and target->color == Color::BLACK) {
                auto direction = target->get_direction();
                auto *sibling = target->get_sibling();
                auto *distant = target->get_distant();
                auto *close = target->get_close();

                // case 1
                if (node_t::null_color(sibling) == Color::RED) {
                    sibling->color = Color::BLACK;
                    target->parent->color = Color::RED;
                    rotate(target->parent, direction);
                    continue;
                }

                // case 2
                if (node_t::null_color(close) == Color::BLACK and node_t::null_color(distant) == Color::BLACK) {
                    sibling->color = Color::RED;
                    target = target->parent;
                    continue;
                }

                // case 3
                if (node_t::null_color(distant) == Color::BLACK) {
                    close->color = Color::BLACK;
                    sibling->color = Color::RED;
                    rotate(sibling, !direction);
                    continue;
                }

                // case 4
                sibling->color = target->parent->color;
                target->parent->color = Color::BLACK;
                distant->color = Color::BLACK;
                rotate(target->parent, direction);
                break;
            }
            target->color = Color::BLACK;
        }

        void transplant(node_t *target, node_t *source) {
            auto *parent = target->parent;
            parent->swap_child(target, source);
        }

        node_t *minimum(node_t *target) {
            while (target->left != nullptr) {
                target = target->left;
            }
            return target;
        }

        [[nodiscard]] std::size_t size(node_t *node) const {
            if (node == nullptr)
                return 0;
            return 1 + size(node->left) + size(node->right);
        }

        std::size_t distance(node_t *start, node_t *destination) const {
            if (start == nullptr or start == destination)
                return 0;
            return 1 + distance(start->parent, destination);
        }

        bool subtree_of(node_t *start, node_t *parent) const {
            if (start == parent)
                return true;

            if (start == nullptr)
                return false;

            return subtree_of(start->parent, parent);
        }

        bool subtree_of_alt(node_t *start, node_t *goal) const {
            if (goal == start)
                return true;

            if (start == nullptr)
                return false;

            auto next_node = start->get_child(start->compare_key(goal->key));
            return subtree_of_alt(next_node, goal);
        }

        void show_tree(node_t *start) const {
            if (start == nullptr) {
                printf("Empty Tree.\n");
                return;
            }

            std::vector<node_t *> frontier = {start};
            while (!frontier.empty()) {
                auto *cur_node = frontier.back();
                auto *left_child = cur_node->left;
                auto *right_child = cur_node->right;
                frontier.pop_back();

                if (left_child == nullptr and right_child == nullptr)
                    continue;

                printf("pointer: 0x%lx\n", (unsigned long) cur_node);

                if (cur_node->color == Color::BLACK)
                    printf("(%s)[%s] Black\n", cur_node->key.data(), cur_node->value.data());
                else
                    printf("(%s)[%s] Red\n", cur_node->key.data(), cur_node->value.data());


                if (left_child == nullptr) {
                    printf("    left null pointer: 0x%lx\n", (unsigned long) left_child);
                } else {
                    if (left_child->color == Color::BLACK)
                        printf("    (%s)[%s] Black\n", left_child->key.data(), left_child->value.data());
                    else
                        printf("    (%s)[%s] Red\n", left_child->key.data(), left_child->value.data());
                    frontier.push_back(left_child);
                }

                if (right_child == nullptr) {
                    printf("    right null pointer: 0x%lx\n", (unsigned long) right_child);
                } else {
                    if (right_child->color == Color::BLACK)
                        printf("    (%s)[%s] Black\n", right_child->key.data(), right_child->value.data());
                    else
                        printf("    (%s)[%s] Red\n", right_child->key.data(), right_child->value.data());
                    frontier.push_back(right_child);
                }
            }
        }

        int check_tree_dfs_util(node_t *node) {
            // no more check for leaf node
            if (node == nullptr) {
                return 1;
            }

            // check value
            if (node->left != nullptr and node->left->key > node->key) {
                fprintf(stderr, "[ERROR] left child's value is larger than parent's.\n");
                return 0;
            }
            if (node->right != nullptr and node->right->key < node->key) {
                fprintf(stderr, "[ERROR] right child's value is smaller than parent's.\n");
                return 0;
            }

            // check rule 4
            if (node->color == Color::RED) {
                if (node->left != nullptr and node->left->color == Color::RED) {
                    fprintf(stderr, "[ERROR] rule 4 is violated.\n");
                    return 0;
                }

                if (node->right != nullptr and node->right->color == Color::RED) {
                    fprintf(stderr, "[ERROR] rule 4 is violated.\n");
                    return 0;
                }
            }

            // check rule 4 and 5 recursively
            int left_height = check_tree_dfs_util(node->left);
            int right_height = check_tree_dfs_util(node->right);

            // error happens in subtree
            if (left_height == 0 or right_height == 0) {
                return 0;
            }

            // error happens in current node
            if (left_height != right_height) {
                fprintf(stderr, "[ERROR] rule 5 is violated.\n");
                return 0;
            }

            return left_height + (node->color == Color::BLACK ? 1 : 0);
        }

    };
}
#endif //ORDERED_MAP_RBTREE_NONE_TREE_H
