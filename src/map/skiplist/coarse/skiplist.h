#ifndef ORDERED_MAP_SKIPLIST_COARSE_SKIPLIST_H
#define ORDERED_MAP_SKIPLIST_COARSE_SKIPLIST_H

#include <vector>
#include <random>
#include <atomic>
#include <array>
#include <tuple>

#include "node.h"
#include "map/imap.h"

namespace map::skiplist::coarse {

    template<class key_t, class value_t, std::size_t max_layers = 32>
    struct skiplist : public imap<key_t, value_t> {
    private:
        typedef node<key_t, value_t> node_t;
        typedef typename node_t::height_t height_t;
        node_t *root;
        height_t root_height;

        // height generator
        height_t random_height() {
            static thread_local std::random_device rd;
            static thread_local std::mt19937 gen{rd()};

            std::geometric_distribution<height_t> distribution{0.75};
            return (distribution(gen) % max_layers) + 1;
        }

    public:
        skiplist() : root(node_t::new_node(max_layers)), root_height(0) {}

        ~skiplist() override {
            auto *node = root;
            while (node != nullptr) {
                auto *next_node = node->next[0];
                free(node);
                node = next_node;
            }
        }

        std::optional<value_t> get(const key_t &get_key) override {
            auto *node = root;
            node->lock_shared();

            auto current_height = root_height;

            for (auto level = current_height - 1; level >= 0; --level) {
                auto *next = node->next[level];
                node_t::null_lock_shared(next);

                while (next != nullptr and next->key < get_key) {
                    node->unlock_shared();

                    node = next;
                    next = node->next[level];

                    node_t::null_lock_shared(next);
                }

                if (next != nullptr and next->key == get_key) {
                    auto value = next->value;
                    next->unlock_shared();
                    node->unlock_shared();
                    return value;
                }

                node_t::null_unlock_shared(next);
            }

            node->unlock_shared();
            return std::nullopt;
        }

        std::optional<value_t> put(const key_t &put_key, const value_t &put_value) override {
            auto node_height = random_height();
            std::array<node_t *, max_layers> previous_nodes{nullptr};

            auto *node = root;
            node->lock();

            auto current_height = root_height;

            // if inserting with new maximum height then remember to not unlock root
            for (auto i = node_height - 1; i >= current_height; --i)
                previous_nodes[i] = root;

            node_t *locked_upper = node_height > current_height ? root : nullptr;
            node_t *next = nullptr;
            for (auto level = current_height - 1; level >= 0; --level) {
                next = node->next[level];
                node_t::null_lock(next);

                // go as far right as possible
                while (next != nullptr and next->key < put_key) {
                    if (node != locked_upper) node->unlock();

                    node = next;
                    next = node->next[level];

                    node_t::null_lock(next);
                }

                // remember right-most node on this level
                if (level < node_height)
                    locked_upper = previous_nodes[level] = node;
                // don't unlock on last level, this could be matching node
                if (level > 0)
                    node_t::null_unlock(next);
            }

            // replace value if found matching node
            if (next != nullptr and next->key == put_key) {
                auto previous_value = next->value;
                next->value = put_value;

                next->unlock();
                unlock_nodes(previous_nodes);

                return previous_value;
            }

            node_t::null_unlock(next);
            node = node_t::new_node(put_key, put_value, node_height);

            // update previous nodes
            for (auto i = 0; i < node_height; ++i) {
                node->next[i] = previous_nodes[i]->next[i];
                previous_nodes[i]->next[i] = node;
            }

            if (node_height > current_height)
                root_height = node_height;
            unlock_nodes(previous_nodes);
            return std::nullopt;
        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            std::array<node_t *, max_layers> previous_nodes{nullptr};

            auto *node = root;
            node->lock();
            auto current_height = root_height;

            node_t *locked_upper = nullptr;
            node_t *next = nullptr;
            for (auto level = current_height - 1; level >= 0; --level) {
                next = node->next[level];
                node_t::null_lock(next);

                // go as far right as possible
                while (next != nullptr and next->key < remove_key) {
                    if (node != locked_upper) node->unlock();

                    node = next;
                    next = node->next[level];

                    node_t::null_lock(next);
                }

                // remember right-most node on this level if it matches the key
                if (next != nullptr and next->key == remove_key)
                    locked_upper = previous_nodes[level] = node;
                // don't unlock on last level, this could be matching node
                if (level > 0)
                    node_t::null_unlock(next);
            }

            if (next == nullptr or next->key != remove_key) {
                node_t::null_unlock(next);
                node_t::null_unlock(node);
                return std::nullopt;
            }

            node = next;
            auto trimmed_height = 0;
            for (auto i = 0; i < current_height and previous_nodes[i] != nullptr; ++i) {
                previous_nodes[i]->next[i] = node->next[i];

                if (previous_nodes[i] == root and node->next[i] == nullptr)
                    trimmed_height++;
            }

            if (trimmed_height > 0)
                root_height = current_height - trimmed_height;

            auto value = node->value;
            node->unlock();
            free(node);
            unlock_nodes(previous_nodes);
            return value;
        }


    private:

        void unlock_nodes(const std::array<node_t*, max_layers>& nodes) {
            node_t::null_unlock(nodes.front());
            for (auto i = 1; i < max_layers and nodes[i] != nullptr; ++i)
                if (nodes[i] != nodes[i - 1])
                    node_t::null_unlock(nodes[i]);
        }
    };

}

#endif //ORDERED_MAP_SKIPLIST_COARSE_SKIPLIST_H
