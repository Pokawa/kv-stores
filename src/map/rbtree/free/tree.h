#ifndef ORDERED_MAP_RBTREE_FREE_TREE_H
#define ORDERED_MAP_RBTREE_FREE_TREE_H

#include "map/imap.h"

#include "recordmgr/record_manager.h"
#include "node.h"
#include "scxrecord.h"
#include "chromatic.h"

namespace map::rbtree::free {

    template<class key_t, class value_t>
    class tree : public imap<key_t, value_t> {
    private:
        typedef record_manager <reclaimer_debra<>, allocator_new<>, pool_none<>, Node<key_t, value_t>, SCXRecord<key_t, value_t>> memory_manager;
        typedef Chromatic <key_t, value_t, less<>, memory_manager> chromatic_tree;
        const value_t retry;
        const value_t no_value;
        const key_t no_key;
        chromatic_tree inner_tree;

        inline static thread_local int local_thread_id = 0;

    public:
        tree(const key_t &no_key_, const value_t &no_value_, const value_t &retry_, int threads) : retry(retry_),
                                                                                                   no_value(no_value_),
                                                                                                   no_key(no_key_),
                                                                                                   inner_tree(no_key,
                                                                                                              no_value,
                                                                                                              retry,
                                                                                                              threads,
                                                                                                              SIGABRT) {}

        void init_thread(int thread_id) override {
            local_thread_id = thread_id;
            inner_tree.initThread(thread_id);
        }

        std::optional<value_t> get(const key_t &get_key) override {
            auto [value, success] = inner_tree.find(local_thread_id, get_key);
            return success ? std::make_optional(value) : std::nullopt;
//            return value;
        }

        std::optional<value_t> put(const key_t &put_key, const value_t &put_value) override {
            auto old_value = inner_tree.insert(local_thread_id, put_key, put_value);
            return old_value != no_value ? std::make_optional(old_value) : std::nullopt;
        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            auto [value, success] = inner_tree.erase(local_thread_id, remove_key);
            return success ? std::make_optional(value) : std::nullopt;
        }

    };

}

#endif //ORDERED_MAP_RBTREE_FREE_TREE_H
