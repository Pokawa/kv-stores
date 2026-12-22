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

namespace map::skipvector::coarse {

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

    public:
        skipvector(const key_t& no_key) {
            heads[0] = new data_node_t(no_key, value_t{});
            for (std::size_t i = 0; i < max_layers; ++i) {
                heads[i + 1] = new index_node_t(no_key, heads[i]);
            }
        }

        ~skipvector() {
            delete as_data_node(heads[0]);
            for (std::size_t i = 0; i < max_layers; ++i) {
                delete as_index_node(heads[i + 1]);
            }
        }


        std::optional<value_t> get(const key_t &get_key) override {
            std::size_t max_height = current_height;
            auto *node = heads[max_height];
            lock(as_shared_mutex(node), false);

            for (std::size_t i = 0; i < max_height; ++i) {
                auto [last_node, lower_node] = traverse_down(as_index_node(node), get_key, max_height - i);
                // both nodes are locked
                unlock(last_node, false);
                node = lower_node;
            }
            auto target_node = traverse_right(as_data_node(node), get_key, false);
            // target node is locked
            auto value = target_node->read(get_key);
            unlock(target_node, false);
            return value;
        }

        std::optional<value_t> put(const key_t &put_key, const value_t &put_value) override {
            auto height = random_height();
            update_current_height(height);
            std::size_t max_height = current_height;

            std::array<index_node_t *, max_layers> visited = {nullptr};
            auto *node = heads[max_height];
            lock(as_shared_mutex(node), true);

            for (std::size_t i = 0; i < max_height; ++i) {
                std::tie(visited[i], node) = traverse_down(as_index_node(node), put_key, max_height - i, true);
                if (i < max_height - height)
                    unlock(visited[i], true);
            }
            auto target_node = traverse_right(as_data_node(node), put_key, true);

            // check if can be updated
            if (target_node->contains(put_key)) {
                auto old_value = target_node->update(put_key, put_value);
                unlock(target_node, true);

                // unlock all index nodes
                for (std::size_t i = 0; i < height; ++i)
                    unlock(visited[max_height - i - 1], true);

                return old_value;
            }

            // If height is 0 then none of the index nodes are frozen
            if (height == 0) {
                target_node->insert_here(put_key, put_value);
                unlock(target_node, true);
                return std::nullopt;
            }

            void *inserted_node = target_node->insert_next(put_key, put_value);
            unlock(target_node, true);

            for (std::size_t i = 1; i < height; ++i) {
                inserted_node = visited[max_height - i]->insert_next(put_key, inserted_node);
                unlock(visited[max_height - i], true);
            }

            visited[max_height - height]->insert_here(put_key, inserted_node);
            unlock(visited[max_height - height], true);
            return std::nullopt;
        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            std::size_t layers_traveled = 0;
            std::size_t max_height = current_height;

            auto *node = heads[max_height];
            lock(as_shared_mutex(node), true);

            for (std::size_t i = 0; i < max_height; layers_traveled = ++i) {
                auto *last_node = traverse_right(as_index_node(node), remove_key, true);
                if (last_node->contains(remove_key)) {
                    node = last_node;
                    break;
                }
                node = jump_down(last_node, remove_key, true);
                unlock(last_node, true);
            }

            if (layers_traveled == max_height) {
                auto *target_node = traverse_right(as_data_node(node), remove_key, true);
                auto value = target_node->remove(remove_key);
                unlock(target_node, true);
                return value;
            }

            for (std::size_t i = layers_traveled; i < max_height - 1; ++i) {
                auto current_node = as_index_node(node);
                auto next_node = as_index_node(current_node->remove(remove_key).value());

                // move lock
                lock(next_node, true);
                unlock(current_node, true);

                next_node->make_orphan();
                node = next_node;
            }

            auto *current_node = as_index_node(node);
            auto *target_node = as_data_node(current_node->remove(remove_key).value());

            lock(target_node, true);
            unlock(current_node, true);

            target_node->make_orphan();
            auto value = target_node->remove(remove_key);
            unlock(target_node, true);

            return value;
        }

    private:
        std::pair<index_node_t *, void *>
        traverse_down(index_node_t *node, const key_t &traverse_key, std::size_t level, bool modifying = false) {
            // node is locked
            auto last_node = traverse_right(node, traverse_key, modifying);
            // last node is locked
            auto lower_node = jump_down(last_node, traverse_key, modifying);
            // both are locked
            return {last_node, lower_node};
        }

        void *jump_down(index_node_t *node, const key_t &jump_key, bool modifying) {
            auto *lower_node = node->get_closest(jump_key);
            lock(as_shared_mutex(lower_node), modifying);
            return lower_node;
        }

        template<class node_type>
        node_type *traverse_right(node_type *node, const key_t &traverse_key, bool modifying) {
            // node is locked
            while (true) {
                auto *next = node->get_next();
                if (next == nullptr)
                    break;

                // lock next node, coupling
                lock(next, modifying);

                if (next->is_orphan() and ((modifying or next->is_empty()) and node->can_merge(next))) {
                    node->merge(next);
                    continue;
                }

                // end
                if (next->minimal_is_bigger(traverse_key)) {
                    unlock(next, modifying);
                    break;
                }

                // progress
                unlock(node, modifying);
                node = next;
            }

            // node is locked
            return node;
        }

        data_node_t *as_data_node(void *node) {
            return static_cast<data_node_t *>(node);
        }

        index_node_t *as_index_node(void *node) {
            return static_cast<index_node_t *>(node);
        }

        std::shared_mutex *as_shared_mutex(void *node) {
            return static_cast<std::shared_mutex *>(node);
        }

        void lock(std::shared_mutex *node, bool uniq) {
            if (uniq) {
                node->lock();
            } else {
                node->lock_shared();
            }
        }

        void unlock(std::shared_mutex *node, bool uniq) {
            if (uniq) {
                node->unlock();
            } else {
                node->unlock_shared();
            }
        }

        void update_current_height(std::size_t new_height) {
            std::size_t old_height;
            do {
                old_height = current_height.load(std::memory_order_relaxed);
            } while (new_height > old_height &&
                     !current_height.compare_exchange_strong(old_height, new_height,
                                                             std::memory_order_release, std::memory_order_relaxed));
        }
    };

}