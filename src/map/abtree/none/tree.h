#pragma once

#include <memory>
#include "impl.h"
#include "map/imap.h"
#include "epochgc/garbage_collector.hpp"
#include "epochgc/reader_guard.hpp"

namespace map::abtree::none {

    template<class key_t, class value_t, std::size_t degree = 32>
    class tree : public imap<key_t, value_t> {
        typedef ABTreeOptik<key_t, value_t, degree, std::less<key_t>> tree_t;
        
        tree_t inner_tree;
        
    public:
        tree(const key_t &no_key, const value_t& no_value)
                : inner_tree(key_t{}, no_key, no_value) {}

        std::optional<value_t> get(const key_t &get_key) override {
            auto val = inner_tree.find(get_key);
            return val == inner_tree.NO_VALUE ? std::nullopt : std::make_optional(val);
        }

        std::optional<value_t> put(const key_t &put_key, const value_t &put_value) override {
            auto val = inner_tree.tryInsert(put_key, put_value);
            return val == inner_tree.NO_VALUE ? std::nullopt : std::make_optional(val);

        }

        std::optional<value_t> remove(const key_t &remove_key) override {
            auto val = inner_tree.tryErase(remove_key);
            return val == inner_tree.NO_VALUE ? std::nullopt : std::make_optional(val);
        }
    private:
    };

}