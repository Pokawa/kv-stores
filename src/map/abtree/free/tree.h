#pragma once

#include "impl.h"
#include "map/imap.h"

namespace map::abtree::free {

    template<class key_t, class value_t, std::size_t degree = 32>
    class tree : public imap<key_t, value_t> {
        typedef abtree_ns::Node<degree, key_t> node_t;
        typedef record_manager <reclaimer_debra<>, allocator_new<>, pool_none<>, node_t> record_manager_t;
        typedef abtree_ns::abtree<degree, key_t, std::less<key_t>, record_manager_t> tree_t;

        tree_t inner_tree;

        inline static thread_local int local_thread_id = 0;

    public:
        tree(const value_t& no_value, std::size_t threads)
                : inner_tree(threads, key_t{}, reinterpret_cast<void*>(no_value)) {}

        void init_thread(int thread_id) override {
            local_thread_id = thread_id;
            inner_tree.initThread(thread_id);
        }

        std::optional<value_t> get(const key_t &get_key) override {
            auto [value, success] = inner_tree.find(local_thread_id, get_key);
            return success ? std::make_optional(reinterpret_cast<value_t>(value)) : std::nullopt;
        }

        std::optional<value_t> put(const key_t &put_key, const value_t &put_value) override {
            auto value = inner_tree.insert(local_thread_id, put_key, reinterpret_cast<void*>(put_value));
            return value != inner_tree.NO_VALUE ? std::make_optional(reinterpret_cast<value_t>(value)) : std::nullopt;
        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            auto [value, success] = inner_tree.erase(local_thread_id, remove_key);
            return success ? std::make_optional(reinterpret_cast<value_t>(value)) : std::nullopt;
        }
    private:
    };

}