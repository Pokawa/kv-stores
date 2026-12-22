#ifndef ORDERED_MAP_SKIPLIST_NONE_SKIPLIST_H
#define ORDERED_MAP_SKIPLIST_NONE_SKIPLIST_H

#include <vector>
#include <random>

#include "node.h"
#include "map/imap.h"

namespace map::skiplist::none {

    template<class key_t, class value_t>
    struct skiplist : public imap<key_t, value_t> {
    private:
        typedef node<key_t, value_t> node_t;
        typedef typename node_t::height_t height_t;
        node_t *root;
        height_t current_height;


        // height generator
        static constexpr height_t MAX_HEIGHT = 32;
        height_t random_height() {
            static std::random_device rd;
            static std::mt19937 gen{rd()};

            std::geometric_distribution<height_t> distribution{0.75};
            return (distribution(gen) % MAX_HEIGHT) + 1;
        }

        void trim_height() {
            for (auto i = current_height - 1; i >= 0 and root->next[i] == nullptr; --i, --current_height);
        }

    public:
        skiplist() : root(node_t::new_node(MAX_HEIGHT)), current_height(0) {}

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
            for (auto level = current_height - 1; level >= 0; --level) {
                auto* next = node->next[level];

                while (next != nullptr and next->key < get_key) {
                    node = next;
                    next = node->next[level];
                }

                if (next != nullptr and next->key == get_key)
                    return next->value;
            };
            return std::nullopt;
        }

        std::optional<value_t> put(const key_t &put_key, const value_t &put_value) override {
            auto [node, previous_nodes] = find_node(put_key);
            if (node != nullptr) {
                auto previous_value = node->value;
                node->value = put_value;
                return previous_value;
            }

            // detect height change
            auto height = random_height();
            node = node_t::new_node(put_key, put_value, height);

            // update root if new height is bigger than previous
            for (auto i = height - 1; i >= current_height; --i)
                previous_nodes[i] = root;
            current_height = std::max(height, current_height);

            // update previous nodes
            for (auto i = 0; i < height; ++i) {
                node->next[i] = previous_nodes[i]->next[i];
                previous_nodes[i]->next[i] = node;
            }

            return std::nullopt;
        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            auto [node, previous_nodes] = find_node(remove_key);
            if (node == nullptr) {
                return std::nullopt;
            }

            auto value = node->value;
            for (auto i = 0; i < current_height; ++i) {
                if (previous_nodes[i]->next[i] != node) break;
                previous_nodes[i]->next[i] = node->next[i];
            }

            free(node);
            trim_height();
            return value;
        }


    private:
        std::pair<node_t*, std::array<node_t*, MAX_HEIGHT>> find_node(const key_t &find_key) {
            auto height = current_height;
            std::array<node_t*, MAX_HEIGHT> previous_nodes{nullptr};

            if (height == 0)
                return {nullptr, previous_nodes};

            auto *node = root;

            for (auto level = current_height - 1; level >= 0; --level) {
                auto* next = node->next[level];

                // go as far right as possible
                while (next != nullptr and next->key < find_key) {
                    node = next;
                    next = node->next[level];
                }

                // remember right-most node on this level
                previous_nodes[level] = node;
            }

            // get next node, potentially the one we're looking for
            auto *next = node->next[0];
            auto *found = next != nullptr and next->key == find_key ? next : nullptr;
            return {found, previous_nodes};
        }
    };

}

#endif //ORDERED_MAP_SKIPLIST_NONE_SKIPLIST_H
