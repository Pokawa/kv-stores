#ifndef MAP_SKIPVECTOR_FINE_SKIPVECTOR_H
#define MAP_SKIPVECTOR_FINE_SKIPVECTOR_H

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
#include "memory/epochgc/garbage_collector.hpp"
#include "memory/epochgc/reader_guard.hpp"

namespace map::skipvector::fine {

    template<class key_t, class value_t, std::size_t max_layers = 32, std::size_t vector_size = 32>
    class skipvector : public imap<key_t, value_t> {
    private:
        typedef node<key_t, value_t, vector_size, unsorted_vector_map> data_node_t;
        typedef node<key_t, void *, vector_size, sorted_vector_map> index_node_t;


        // height generator
        std::atomic<std::size_t> current_height{0};
        std::size_t random_height() {
            static thread_local std::random_device rd;
            static thread_local std::mt19937 gen{rd()};

            const double p = (max_layers - 1.0) / max_layers;
            std::geometric_distribution<std::size_t> distribution{p};
            return (distribution(gen) % max_layers);
        }

        std::array<void *, max_layers + 1> heads{nullptr};
        memory::epochgc::garbage_collector<index_node_t> index_node_collector;
        memory::epochgc::garbage_collector<data_node_t> data_node_collector;

    public:
        skipvector(const key_t& no_key) {
            heads[0] = new data_node_t(no_key, {});
            for (std::size_t i = 0; i < max_layers; ++i) {
                heads[i + 1] = new index_node_t(no_key, heads[i]);
            }
        }

        ~skipvector() {
            delete as_data_node(heads[0]);
            for (std::size_t i = 0; i < max_layers; ++i) {
                delete as_index_node(heads[i + 1]);
            }
            index_node_collector.flush();
            data_node_collector.flush();
        }


        std::optional<value_t> get(const key_t &get_key) override {
            auto guard = memory::epochgc::reader_guard();

            std::optional<std::optional<value_t>> try_get_result;
            do {
                try_get_result = try_get(get_key);
            } while (not try_get_result.has_value());

            return try_get_result.value();
        }

        std::optional<value_t> put(const key_t &put_key, const value_t &put_value) override {
            auto guard = memory::epochgc::reader_guard();
            auto height = random_height();
            update_current_height(height);
            std::size_t max_height = current_height;

            std::optional<std::pair<data_node_t*, std::array<index_node_t *, max_layers>>> try_find_result;
            do {
                try_find_result = try_find_put_target(put_key, height, max_height);
            } while (not try_find_result.has_value());
            auto [target_node, visited] = try_find_result.value();

            // check if can be updated
            if (target_node->contains(put_key)) {
                auto previous_value = target_node->update(put_key, put_value);
                target_node->release_and_thaw();

                // thaw all index nodes
                for (std::size_t i = 0; i < height; ++i) {
                    visited[max_height - i - 1]->thaw();
                }

                return previous_value;
            }

            // If height is 0 then none of the index nodes are frozen
            if (height == 0) {
                target_node->insert_here(put_key, put_value);
                target_node->release_and_thaw();
                return std::nullopt;
            }

            void *inserted_node = target_node->insert_next(put_key, put_value);
            target_node->release_and_thaw();

            for (std::size_t i = 1; i < height; ++i) {
                visited[max_height - i]->acquire();
                inserted_node = visited[max_height - i]->insert_next(put_key, inserted_node);
                visited[max_height - i]->release_and_thaw();
            }

            visited[max_height - height]->acquire();
            visited[max_height - height]->insert_here(put_key, inserted_node);
            visited[max_height - height]->release_and_thaw();

            return std::nullopt;
        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            auto guard = memory::epochgc::reader_guard();

            std::optional<data_node_t*> try_find_result;
            do {
                try_find_result = try_find_remove_target(remove_key);
            } while (not try_find_result.has_value());

            auto target_node = try_find_result.value();
            auto value = target_node->remove(remove_key);
            target_node->release();
            return value;
        }

    private:
        std::optional<std::optional<value_t>> try_get(const key_t &get_key) {
            std::size_t max_height = current_height;
            void *node = heads[max_height];
            std::uint64_t seq_num = as_sequence_lock(node)->sequence_number();

            for (std::size_t i = 0; i < max_height; ++i) {
                auto traverse_result = try_traverse_down(as_index_node(node), seq_num, get_key, max_height - i, false);
                if (not traverse_result.has_value())
                    return std::nullopt;
                std::tie(node, seq_num) = traverse_result.value();
            }

            return try_traverse_right_and_read(as_data_node(node), seq_num, get_key);
        }

        std::optional<std::pair<data_node_t*, std::array<index_node_t *, max_layers>>>
        try_find_put_target(const key_t &put_key, std::size_t height, std::size_t max_height) {
            std::array<index_node_t *, max_layers> visited = {nullptr};

            auto *node = heads[max_height];
            auto seq_num = as_sequence_lock(node)->sequence_number();
            for (std::size_t i = 0; i < max_height; ++i) {
                if (i < max_height - height) {
                    auto traverse_result = try_traverse_down(as_index_node(node), seq_num, put_key, max_height - i,
                                                             true);
                    if (not traverse_result.has_value()) return std::nullopt;
                    std::tie(node, seq_num) = traverse_result.value();
                } else {
                    auto traverse_result = try_traverse_down_and_freeze(as_index_node(node), seq_num, max_height - i,
                                                                        put_key);
                    if (not traverse_result.has_value()) {
                        seq_num = as_sequence_lock(node)->sequence_number();
                        --i;
                        continue;
                    }
                    std::tie(node, seq_num, visited.at(i)) = traverse_result.value();
                }
            }

            while(true) {
                auto traverse_result = try_traverse_right_and_freeze(as_data_node(node), seq_num, put_key);
                if (traverse_result.has_value()) {
                    auto [target_node, target_seq_num] = traverse_result.value();
                    target_node->acquire();
                    return std::make_pair(target_node, visited);
                }
                seq_num = as_sequence_lock(node)->sequence_number();
            }
        }

        std::optional<data_node_t*> try_find_remove_target(const key_t &remove_key) {
            std::size_t max_height = current_height;
            std::size_t layers_traveled = 0;
            void *node = heads[max_height];
            auto seq_num = as_sequence_lock(node)->sequence_number();

            // iterate over index layers
            for (std::size_t i = 0; i < max_height; layers_traveled = ++i) {
                auto traverse_result = try_traverse_right(as_index_node(node), seq_num, remove_key, true);
                if (not traverse_result.has_value()) return std::nullopt;
                std::tie(node, seq_num) = traverse_result.value();

                auto current_node = as_index_node(node);
                // if contains then traversing is no more needed
                if (current_node->contains(remove_key)) {
                    // lock the node
                    if (not current_node->try_upgrade(seq_num))
                        return std::nullopt;

                    break;
                }

                // go level lower
//                auto lower_node = jump_down(current_node, remove_key, max_height - i);
                auto lower_node = current_node->get_closest(remove_key);
                auto exchange_result = try_exchange_down(current_node, seq_num, lower_node);
                if (not exchange_result.has_value()) return std::nullopt;
                std::tie(node, seq_num) = exchange_result.value();
            }

            // no key in index layers
            if (layers_traveled == max_height) {
                auto traverse_result = try_traverse_right(as_data_node(node), seq_num, remove_key, true);
                if (not traverse_result.has_value()) return std::nullopt;

                auto [target_node, target_seq_num] = traverse_result.value();

                // lock
                if (not target_node->try_upgrade(target_seq_num))
                    return std::nullopt;

                return target_node;
            }

            // key in index layers
            for (std::size_t i = layers_traveled; i < max_height; ++i) {
                auto current_node = as_index_node(node);
                auto next_node = as_sequence_lock(current_node->remove(remove_key).value());
                next_node->acquire();
                next_node->make_orphan();
                current_node->release();
                node = next_node;
            }

            return as_data_node(node);
        }

        std::optional<std::tuple<void *, std::uint64_t, index_node_t *>>
        try_traverse_down_and_freeze(index_node_t *node, std::uint64_t seq_num, std::size_t level, const key_t &traverse_key) {
            auto traverse_result = try_traverse_right_and_freeze(node, seq_num, traverse_key);
            if (not traverse_result.has_value()) return std::nullopt;

            auto [last_node, last_seq_num] = traverse_result.value();
//            auto lower_node = jump_down(last_node, traverse_key, level);
            auto lower_node = last_node->get_closest(traverse_key);

            auto exchange_result = try_exchange_down(last_node, last_seq_num, lower_node);
            if (not exchange_result.has_value()) {
                last_node->thaw();
                return std::nullopt;
            }

            auto [_, lower_seq_num] = exchange_result.value();
            return std::make_tuple(lower_node, lower_seq_num, last_node);
        }

        std::optional<std::pair<void *, std::uint64_t>>
        try_traverse_down(index_node_t *node, std::uint64_t seq_num, const key_t &traverse_key, std::size_t level,
                          bool is_merging) {
            auto traverse_result = try_traverse_right(as_index_node(node), seq_num, traverse_key, is_merging);
            if (not traverse_result.has_value()) return std::nullopt;

            auto [last_node, last_seq_num] = traverse_result.value();
//            auto lower_node = jump_down(last_node, traverse_key, level);
            auto lower_node = last_node->get_closest(traverse_key);

            return try_exchange_down(last_node, last_seq_num, lower_node);
        }

        std::optional<std::optional<value_t>>
        try_traverse_right_and_read(data_node_t *node, std::uint64_t seq_num, const key_t &traverse_key) {
            auto traverse_result = try_traverse_right(node, seq_num, traverse_key, false);
            if (not traverse_result.has_value())
                return std::nullopt;

            auto [target_node, target_seq_num] = traverse_result.value();
            auto value = target_node->read(traverse_key);
            if (not target_node->verify(target_seq_num))
                return std::nullopt;
            return value;
        }

        template<class node_type>
        std::optional<std::pair<node_type *, std::uint64_t>>
        try_traverse_right_and_freeze(node_type *node, std::uint64_t seq_num, const key_t &traverse_key) {
            auto traverse_result = try_traverse_right(node, seq_num, traverse_key, true);
            if (not traverse_result.has_value())
                return std::nullopt;

            std::tie(node, seq_num) = traverse_result.value();
            if (not node->try_freeze())
                return std::nullopt;
            return std::make_pair(node, seq_num);
        }

        std::optional<std::pair<void *, std::uint64_t>>
        try_exchange_down(index_node_t *node, std::uint64_t seq_num, void *new_node) {
            if (not node->verify(seq_num))
                return std::nullopt;
            auto new_seq_num = as_sequence_lock(new_node)->sequence_number();
            if (not node->verify(seq_num))
                return std::nullopt;
            return std::make_pair(new_node, new_seq_num);
        }

        template<class node_type>
        std::optional<std::pair<node_type *, std::uint64_t>>
        try_traverse_right(node_type *node, std::uint64_t seq_num, const key_t &traverse_key, bool is_merging) {
            while (true) {
                // get next and verify
                auto *next = node->get_next();
                if (not node->verify(seq_num))
                    return std::nullopt;
                if (next == nullptr)
                    break;
                auto next_seq_num = next->sequence_number();

                // try merging
                if (next->is_orphan() and ((is_merging or next->is_empty()) and node->can_merge(next))) {
                    if (not node->try_upgrade(seq_num)) {
                        return std::nullopt;
                    }

                    if (not next->try_upgrade(next_seq_num)) {
                        node->release();
                        return std::nullopt;
                    }

                    node->merge(next);
                    retire_node(next);
                    next->release();
                    node->release();
                    continue;
                }

                // try traversing
                if (next->minimal_is_bigger(traverse_key)) {
                    if (not next->verify(next_seq_num))
                        return std::nullopt;
                    break;
                } else {
                    if (not node->verify(seq_num))
                        return std::nullopt;
                    node = next;
                    seq_num = next_seq_num;
                }
            }

            return std::make_pair(node, seq_num);
        }

        void update_current_height(std::size_t new_height) {
            std::size_t old_height;
            do {
                old_height = current_height.load(std::memory_order_relaxed);
            } while (new_height > old_height &&
                     !current_height.compare_exchange_strong(old_height, new_height,
                                                             std::memory_order_release, std::memory_order_relaxed));
        }

        void *jump_down(index_node_t* node, const key_t& jump_key, std::size_t level) {
            return is_first_node(node, level) ? heads[level - 1] : node->get_closest(jump_key);
        }

        bool is_first_node(void* node, std::size_t level) {
            return node == heads[level];
        }

        void retire_node(index_node_t *node) {
            index_node_collector.retire(node);
        }

        void retire_node(data_node_t *node) {
            data_node_collector.retire(node);
        }

        data_node_t *as_data_node(void *node) {
            return static_cast<data_node_t *>(node);
        }

        index_node_t *as_index_node(void *node) {
            return static_cast<index_node_t *>(node);
        }

        sequence_lock *as_sequence_lock(void *node) {
            return static_cast<sequence_lock *>(node);
        }
    };

}

#endif