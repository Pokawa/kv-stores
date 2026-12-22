#ifndef ORDERED_MAP_SKIPLIST_FREE_SKIPLIST_H
#define ORDERED_MAP_SKIPLIST_FREE_SKIPLIST_H

#include <vector>
#include <random>
#include <atomic>
#include <array>
#include <tuple>
#include <malloc.h>
#include <cstdlib>

#include <memory/epochgc/garbage_collector.hpp>
#include <memory/epochgc/reader_guard.hpp>

#include "node.h"
#include "map/imap.h"


namespace map::skiplist::free {

    template<class key_t, class value_t, std::size_t max_layers = 32>
    struct skiplist : public imap<key_t, value_t> {
    private:
        typedef node<key_t, value_t> node_t;
        typedef typename node_t::height_t height_t;

        node_t *root;
        memory::epochgc::garbage_collector<node_t, true> node_collector;
        memory::epochgc::garbage_collector<value_t> value_collector;

        // height generator
        std::atomic<height_t> current_height{0};
        height_t random_height() {
            static thread_local std::random_device rd;
            static thread_local std::mt19937 gen{rd()};
            
            std::geometric_distribution<height_t> distribution{0.75};
            return (distribution(gen) % max_layers) + 1;
        }

    public:
        skiplist() : root(node_t::new_node(max_layers)){}

        ~skiplist() override {
            auto *node = root;
            while (node != nullptr) {
                auto *next_node = node->get_next(0);
                ::free(node);
                node = next_node;
            }
        }

        std::optional<value_t> get(const key_t &get_key) override {
            auto guard = memory::epochgc::reader_guard();

            // search list for node
            auto [_, successors] = find_predecessors_and_successors(get_key);
            auto *node = successors[0];

            // return value if node matches
            return node != nullptr and node->key == get_key ? node->get_value() : std::nullopt;
        }

        std::optional<value_t> put(const key_t &put_key, const value_t &put_value) override {
            auto guard = memory::epochgc::reader_guard();

            // alocate new node
            auto new_node_height = random_height();
            update_current_height(new_node_height);
            auto *new_node = node_t::new_node(put_key, put_value, new_node_height);

            retry:
            // search list for node
            auto [predecessors, successors] = find_predecessors_and_successors(put_key);

            // check if node exists
            auto *node = successors[0];
            if (node != nullptr and node->key == put_key) {
                // try to update the value
                auto old_value = node->update_value(put_value);

                // if node is being deleted
                if (not old_value.has_value()) {
                    // help marking the deleted node
                    node->mark_node();
                    goto retry;
                }

                // add previous value to garbage collector and return
                std::free(new_node);
                return old_value;
            }

            // fill the forward references in new node
            for (auto level = 0; level < new_node_height; ++level) {
                new_node->set_next(level, successors[level]);
            }

            // try to add new node to the level 0 list
            if (not predecessors[0]->cas_next(0, successors[0], new_node))
                goto retry;

            // update forward references on all levels
            for (auto level = 1; level < new_node_height; ++level) {
                while (true) {
                    // get current level predecessor and successor
                    auto *predecessor = predecessors[level];
                    auto *successor = successors[level];

                    // check for old reference
                    if (successor != nullptr and successor->key == put_key)
                        successor = node_t::unmark(successor->get_next(level));

                    // update forward reference on new node if successor changed, break if node got marked
                    auto *new_next = new_node->get_next(level);
                    if (new_next != successor and
                        not new_node->cas_next(level, node_t::unmark(new_next), successor))
                        return std::nullopt;

                    // update forward reference, break if successful
                    if (predecessor->cas_next(level, successor, new_node))
                        break;

                    // update unsuccessful, have to research the predecessors and successors
                    std::tie(predecessors, successors) = find_predecessors_and_successors(put_key);
                }
            }

            // return nothing; no previous value
            return std::nullopt;
        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            auto guard = memory::epochgc::reader_guard();

            // search list for node
            auto [_, successors] = find_predecessors_and_successors(remove_key);
            auto *node = successors[0];

            // return if not found
            if (node == nullptr or node->key != remove_key)
                return std::nullopt;

            // get value address
            auto value = node->remove_value();

            // other thread is already deleting the node
            if (not value.has_value()) {
                return std::nullopt;
            }

            // mark the pointers
            node->mark_node();

            // run search to unlink on all levels
            find_predecessors_and_successors(remove_key);

            // copy removed value and retire objects to reclaim memory
            node_collector.retire(node);
            return value;
        }


    private:
        std::pair<std::array<node_t *, max_layers>, std::array<node_t *, max_layers>>
        find_predecessors_and_successors(const key_t &find_key) {
            retry:
            std::array<node_t *, max_layers> predecessors{nullptr};
            std::array<node_t *, max_layers> successors{nullptr};

            auto height = current_height.load();
            auto *left = root;
            for (auto level = height - 1; level >= 0; --level) {
                auto *left_next = left->get_next(level);

                // retry if current node got marked
                if (node_t::is_marked(left_next))
                    goto retry;

                // try to find predecessor and successor that are not marked
                node_t *right = left_next, *right_next = nullptr;
                while (true) {
                    while (right != nullptr) {
                        right_next = right->get_next(level);
                        if (not node_t::is_marked(right_next))
                            break;
                        right = node_t::unmark(right_next);
                    }

                    if (right == nullptr or right->key >= find_key)
                        break;

                    left = right;
                    left_next = right_next;
                    right = right_next;
                }

                // if there are marked nodes between left and right then unlink them on this level
                if (left_next != right and not left->cas_next(level, left_next, right))
                    goto retry;

                // save predecessor and successor
                predecessors[level] = left;
                successors[level] = right;
            }

            return {predecessors, successors};
        }

        void update_current_height(height_t new_height) {
            height_t old_height;
            do {
                old_height = current_height.load(std::memory_order_relaxed);
            } while (new_height > old_height &&
                     !current_height.compare_exchange_strong(old_height, new_height,
                                                             std::memory_order_release, std::memory_order_relaxed));
        }

    };

}

#endif //ORDERED_MAP_SKIPLIST_FREE_SKIPLIST_H
