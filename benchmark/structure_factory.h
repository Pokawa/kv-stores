#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>
#include "map/map.h"
#include "map/imap.h"

namespace benchmark {


    template<class key_t, class value_t, std::size_t node_size = 32, std::size_t max_layers = 32>
    class map_factory {
        const key_t no_key;
        const value_t no_value;
        const value_t retry;
        const std::size_t threads;

        enum class map_t {
            NONE_RBTREE,
            COARSE_RBTREE,
            FINE_RBTREE,
            FREE_RBTREE,

            NONE_ABTREE,
            COARSE_ABTREE,
            FINE_ABTREE,
            FREE_ABTREE,

            NONE_SKIPLIST,
            COARSE_SKIPLIST,
            FINE_SKIPLIST,
            FREE_SKIPLIST,

            NONE_SKIPVECTOR,
            COARSE_SKIPVECTOR,
            FINE_SKIPVECTOR,
        };

        std::unordered_map<std::string, map_t> map_by_name;

        void populate_names() {
            map_by_name["none_rbtree"] = map_t::NONE_RBTREE;
            map_by_name["coarse_rbtree"] = map_t::COARSE_RBTREE;
            map_by_name["fine_rbtree"] = map_t::FINE_RBTREE;
            map_by_name["free_rbtree"] = map_t::FREE_RBTREE;

            map_by_name["none_abtree"] = map_t::NONE_ABTREE;
            map_by_name["coarse_abtree"] = map_t::COARSE_ABTREE;
            map_by_name["fine_abtree"] = map_t::FINE_ABTREE;
            map_by_name["free_abtree"] = map_t::FREE_ABTREE;

            map_by_name["none_skiplist"] = map_t::NONE_SKIPLIST;
            map_by_name["coarse_skiplist"] = map_t::COARSE_SKIPLIST;
            map_by_name["fine_skiplist"] = map_t::FINE_SKIPLIST;
            map_by_name["free_skiplist"] = map_t::FREE_SKIPLIST;

            map_by_name["none_skipvector"] = map_t::NONE_SKIPVECTOR;
            map_by_name["coarse_skipvector"] = map_t::COARSE_SKIPVECTOR;
            map_by_name["fine_skipvector"] = map_t::FINE_SKIPVECTOR;
        }


    public:
        map_factory(const key_t &no_key_, const value_t &no_value_,
                    const value_t &retry_, std::size_t threads_)
                : no_key(no_key_), no_value(no_value_), retry(retry_), threads(threads_) {
            populate_names();
        }

        map::imap<key_t, value_t> *create(const std::string &structure_name) {
            switch (map_by_name.at(structure_name)) {
                case map_t::NONE_RBTREE:
                    return new none_rbtree<key_t, value_t>();
                case map_t::COARSE_RBTREE:
                    return new coarse_rbtree<key_t, value_t>();
                case map_t::FINE_RBTREE:
                    return new fine_rbtree<key_t, value_t>();
                case map_t::FREE_RBTREE:
                    return new free_rbtree<key_t, value_t>(no_key, no_value, retry, threads);

                case map_t::NONE_ABTREE:
                    return new none_abtree<key_t, value_t, node_size>(no_key, no_value);
                case map_t::COARSE_ABTREE:
                    return new coarse_abtree<key_t, value_t, node_size>(no_key, no_value);
                case map_t::FINE_ABTREE:
                    return new fine_abtree<key_t, value_t, node_size>(no_key, no_value);
                case map_t::FREE_ABTREE:
                    return new free_abtree<key_t, value_t, node_size>(no_value, threads);

                case map_t::NONE_SKIPLIST:
                    return new none_skiplist<key_t, value_t>();
                case map_t::COARSE_SKIPLIST:
                    return new coarse_skiplist<key_t, value_t>();
                case map_t::FINE_SKIPLIST:
                    return new fine_skiplist<key_t, value_t>();
                case map_t::FREE_SKIPLIST:
                    return new free_skiplist<key_t, value_t>();

                case map_t::NONE_SKIPVECTOR:
                    return new none_skipvector<key_t, value_t, node_size, max_layers>();
                case map_t::COARSE_SKIPVECTOR:
                    return new coarse_skipvector<key_t, value_t, node_size, max_layers>(no_key);
                case map_t::FINE_SKIPVECTOR:
                    return new fine_skipvector<key_t, value_t,  node_size, max_layers>(no_key);
            }
        }
    };

}