#ifndef ORDERED_MAP_SKIPLIST_FINE_SKIPLIST_H
#define ORDERED_MAP_SKIPLIST_FINE_SKIPLIST_H

#include <vector>
#include <random>
#include <atomic>
#include <array>
#include <tuple>

#include <memory/epochgc/garbage_collector.hpp>
#include <memory/epochgc/reader_guard.hpp>

#include "node.h"
#include "map/imap.h"


namespace map::skiplist::fine {

    template<class key_t, class value_t, std::size_t max_layers = 32>
    struct skiplist : public imap<key_t, value_t> {
    private:
        typedef node<key_t, value_t> node_t;
        typedef typename node_t::height_t height_t;
        node_t *root;
        std::atomic<height_t> root_height;

        // height generator
        height_t random_height() {
            static thread_local std::random_device rd;
            static thread_local std::mt19937 gen{rd()};

            std::geometric_distribution<height_t> distribution{0.75};
            return (distribution(gen) % max_layers) + 1;
        }

        memory::epochgc::garbage_collector<node_t, true> node_collector;
    public:
        skiplist() : root(node_t::new_node(max_layers)), root_height(0) {}

        ~skiplist() override {
            auto *node = root;
            while (node != nullptr) {
                auto *next_node = node->next[0];
                free(node);
                node = next_node;
            }
            node_collector.flush();
        }

        std::optional<value_t> get(const key_t &get_key) override {
            auto guard = memory::epochgc::reader_guard();

            retry_get:

            auto current_height = get_current_height();
            auto *node = root;
            auto seq_num = node->sequence_number();
            node_t *next = nullptr;
            for (auto level = current_height - 1; level >= 0; --level) {
                auto result = traverse_right(node, seq_num, level, get_key);
                if (not result.has_value())
                    goto retry_get;
                std::tie(node, next, seq_num) = result.value();

                if (next != nullptr and next->key == get_key) {
                    auto next_seq_num = next->sequence_number();
                    auto value = next->value;
                    if (not next->verify(next_seq_num))
                        goto retry_get;
                    return value;
                }
            }

            return std::nullopt;
        }

        std::optional<value_t> put(const key_t &put_key, const value_t &put_value) override {
            auto node_height = random_height();
            auto guard = memory::epochgc::reader_guard();

            retry_put:

            std::array<node_t *, max_layers> previous_nodes{nullptr};

            update_current_height(node_height);
            auto current_height = get_current_height();
            auto *node = root;
            auto seq_num = node->sequence_number();
            node_t *next = nullptr;
            node_t *last = nullptr;
            for (auto level = current_height - 1; level >= 0;) {
                if (level < node_height - 1) {
                    auto result = traverse_right(node, seq_num, level, put_key);
                    if (not result.has_value()) {
                        seq_num = node->sequence_number();
                        continue;
                    }
                    std::tie(last, next, seq_num) = result.value();
                    if (node != previous_nodes[level + 1] and not node->try_freeze()) {
                        seq_num = node->sequence_number();
                        continue;
                    }
                    previous_nodes[level] = node = last;
                } else {
                    auto result = traverse_right(node, seq_num, level, put_key);
                    if (not result.has_value())
                        goto retry_put;
                    std::tie(last, next, seq_num) = result.value();

                    if (level < node_height) {
                        if (not last->try_freeze())
                            goto retry_put;
                        previous_nodes[level] = last;
                    }
                    node = last;
                }
                --level;
            }

            // replace value if found matching node
            if (next != nullptr and next->key == put_key) {
                next->acquire();
                auto previous_value = next->value;
                next->value = put_value;
                next->release();

                for (auto level = node_height - 1; level >= 0; --level)
                    previous_nodes[level]->thaw();

                return previous_value;
            }

            node = node_t::new_node(put_key, put_value, node_height);

            // update previous nodes
            auto level = node_height - 1;
            previous_nodes[level]->acquire();
            node->next[level] = previous_nodes[level]->next[level];
            previous_nodes[level]->next[level] = node;

            for (--level; level >= 0; --level) {
                if (previous_nodes[level] != previous_nodes[level + 1]) {
                    previous_nodes[level + 1]->release_and_thaw();
                    previous_nodes[level]->acquire();
                }
                node->next[level] = previous_nodes[level]->next[level];
                previous_nodes[level]->next[level] = node;
            }

            previous_nodes[0]->release_and_thaw();
            return std::nullopt;
        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            auto guard = memory::epochgc::reader_guard();
            retry_remove:

            auto current_height = get_current_height();
            auto *node = root;
            auto seq_num = node->sequence_number();
            node_t *next_node = nullptr;
            for (auto level = current_height - 1; level >= 0;) {
                auto result = traverse_right(node, seq_num, level, remove_key);
                if (not result.has_value())
                    goto retry_remove;
                std::tie(node, next_node, seq_num) = result.value();

                // remember right-most node on this level if it matches the key
                if (next_node != nullptr and next_node->key == remove_key) {
                    if (not node->try_upgrade(seq_num)) {
                        goto retry_remove;
                    }

                    node->next[level] = next_node->next[level];
//                    next_node->next[level] = nullptr;
                    node->release();
                }

                --level;
            }

            if (next_node != nullptr and next_node->key == remove_key) {
                while (not next_node->is_marked()) {
                    if (next_node->try_mark()) {
//                        node_collector.retire(next_node);
                        return next_node->value;
                    }
                }
            }

            return std::nullopt;
        }


    private:

        std::optional<std::tuple<node_t *, node_t *, sequence_lock::sequence_t>>
        traverse_right(node_t *node, sequence_lock::sequence_t seq_num, height_t level, const key_t &search_key) {
            auto *next = node->next[level];

            if (not node->verify(seq_num))
                return std::nullopt;

            // go as far right as possible
            while (next != nullptr and next->key < search_key) {
                node = next;

                seq_num = node->sequence_number();
                next = node->next[level];

                if (not node->verify(seq_num))
                    return std::nullopt;
            }

            return std::make_tuple(node, next, seq_num);
        }

        height_t get_current_height() {
            return root_height.load(std::memory_order_acquire);
        }

        void update_current_height(height_t new_height) {
            height_t old_height;
            do {
                old_height = root_height.load(std::memory_order_relaxed);
            } while (new_height > old_height &&
                     !root_height.compare_exchange_strong(old_height, new_height,
                                                          std::memory_order_release, std::memory_order_relaxed));
        }
    };

}

#endif //ORDERED_MAP_SKIPLIST_FINE_SKIPLIST_H
