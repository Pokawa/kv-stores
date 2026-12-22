
#include <algorithm>
#include <iostream>
#include <unordered_map>

#include "map/map.h"

int main() {

    coarse_skipvector<std::int64_t, std::int64_t> tree{-1};
//    coarse_skipvector<std::int64_t, std::int64_t> tree;
//    tree.init_thread(0);
    std::unordered_map<int, int> map;

    srand(time(nullptr));

    auto ops = 1000;
    for (int i = 0; i < ops; i++) {
        auto key = rand() % 150 + 1;
        if (i % 100 == 0)
            std::cout << i << " ("  << key << ")" << std::endl;

//        auto key = i % 1000;
        if (rand() % 2) {
            // insert
            auto value = rand() % 100 + 1;
//            auto value = i % 5000;
            map[key] = value;
            tree.put(key, value);
        } else {
            // detele
            map.erase(key);
            tree.remove(key);
        }

        for (auto [map_key, map_value]: map) {
            auto result = tree.get(map_key);
            assert(result.has_value() and result.value() == map_value);

//            std::cout << map_key << " " << result.value_or(0) << std::endl;
        }
    }

//    skiplist.put(1,1);
//    skiplist.put(2,1);
//    skiplist.put(8,1);
//    skiplist.put(3,1);
//    skiplist.put(4,1);
//    skiplist.put(5,1);

    return 0;
}