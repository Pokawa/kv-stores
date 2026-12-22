#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <random>
#include <cassert>
#include <list>

#include "node.h"
#include "vector_map.h"
#include "map/imap.h"

namespace map::skipvector::none {

    template<class key_t, class value_t, std::size_t max_layers = 32, std::size_t vector_size = 32>
    class skipvector : public imap<key_t, value_t> {
    private:
        typedef node<key_t, value_t, vector_size, unsorted_vector_map> data_node_t;
        typedef node<key_t, void *, vector_size, sorted_vector_map> index_node_t;

        // height generator
        std::size_t current_height{0};
        std::size_t random_height() {
            static thread_local std::random_device rd;
            static thread_local std::mt19937 gen{rd()};

            const double p = (max_layers - 1.0) / max_layers;
            std::geometric_distribution<std::size_t> distribution{p};
            return (distribution(gen) % max_layers);
        }

        std::array<void *, max_layers + 1> heads{nullptr};

    public:
        skipvector() {
            heads[0] = new data_node_t(true);
            for (std::size_t i = 0; i < max_layers; ++i) {
                heads[i + 1] = new index_node_t(true);
            }
        }

        ~skipvector() {
            delete as_data_node(heads[0]);
            for (std::size_t i = 0; i < max_layers; ++i) {
                delete as_index_node(heads[i + 1]);
            }
        }


        std::optional<value_t> get(const key_t &get_key) override {
            auto *node = heads[current_height];
            for (std::size_t i = 0; i < current_height; ++i)
                node = traverse_down(as_index_node(node), get_key, current_height - i).second;
            auto target_node = traverse_right(as_data_node(node), get_key, false);
            return target_node->read(get_key);
        }

        std::optional<value_t> put(const key_t &put_key, const value_t &put_value) override {
            auto height = random_height();
            current_height = std::max(current_height, height);

            std::array<index_node_t *, max_layers> visited = {nullptr};
            auto *node = heads[current_height];
            for (std::size_t i = 0; i < current_height; ++i)
                std::tie(visited[i], node) = traverse_down(as_index_node(node), put_key, current_height - i, true);
            auto target_node = traverse_right(as_data_node(node), put_key, true);

            // check if can be updated
            if (target_node->contains(put_key))
                return target_node->update(put_key, put_value);

            // If height is 0 then none of the index nodes are frozen
            if (height == 0) {
                target_node->insert_here(put_key, put_value);
                return std::nullopt;
            }

            void *inserted_node = target_node->insert_next(put_key, put_value);
            for (std::size_t i = 1; i < height; ++i)
                inserted_node = visited[current_height - i]->insert_next(put_key, inserted_node);
            visited[current_height - height]->insert_here(put_key, inserted_node);
            return std::nullopt;
        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            std::size_t layers_traveled = 0;
            auto *node = heads[current_height];
            for (std::size_t i = 0; i < current_height; layers_traveled = ++i) {
                auto *last_node = traverse_right(as_index_node(node), remove_key, true);
                if (last_node->contains(remove_key)) {
                    node = last_node;
                    break;
                }
                node = jump_down(last_node, remove_key, current_height - i);
            }

            if (layers_traveled == current_height) {
                auto *target_node = traverse_right(as_data_node(node), remove_key, true);
                auto value = target_node->remove(remove_key);
                return value;
            }

            for (std::size_t i = layers_traveled; i < current_height - 1; ++i) {
                node = as_index_node(node)->remove(remove_key).value();
                as_index_node(node)->make_orphan();
            }

            node = as_index_node(node)->remove(remove_key).value();
            auto *target_node = as_data_node(node);
            target_node->make_orphan();
            return target_node->remove(remove_key);;
        }

    private:
        std::pair<index_node_t *, void *>
        traverse_down(index_node_t *node, const key_t &traverse_key, std::size_t level, bool is_merging = false) {
            auto last_node = traverse_right(node, traverse_key, is_merging);
            auto lower_node = jump_down(last_node, traverse_key, level);
            return {last_node, lower_node};
        }

        void *jump_down(index_node_t *node, const key_t &jump_key, std::size_t level) {
            auto no_reference = node->is_empty() or node->minimal_is_bigger(jump_key);
            return no_reference ? heads[level - 1] : node->get_closest(jump_key);
        }

        template<class node_type>
        node_type *traverse_right(node_type *node, const key_t &traverse_key, bool is_merging) {
            while (node->is_empty() or node->maximal_is_smaller(traverse_key)) {
                auto *next = node->get_next();
                if (next == nullptr)
                    break;

                if (next->is_orphan() and ((is_merging or next->is_empty()) and node->can_merge(next))) {
                    node->merge(next);
                    delete next;
                    continue;
                }

                if (next->minimal_is_bigger(traverse_key))
                    break;
                node = next;
            }

            return node;
        }

        data_node_t *as_data_node(void *node) {
            return static_cast<data_node_t *>(node);
        }

        index_node_t *as_index_node(void *node) {
            return static_cast<index_node_t *>(node);
        }
    };

}