#ifndef ORDERED_MAP_RBTREE_FINE_ENUM_H
#define ORDERED_MAP_RBTREE_FINE_ENUM_H

namespace map::rbtree::fine {

    enum class Color : char {
        RED, BLACK, DOUBLE_BLACK
    };

    enum class Direction : bool {
        LEFT, RIGHT
    };

    enum class Condition : char {
        UNLINK_REQUIRED, REBALANCE_REQUIRED, PARENT_CHECK, NOTHING_REQUIRED
    };

    enum class Status : char {
        SUCCESS, RETRY, NOTFOUND
    };

}

#endif //ORDERED_MAP_RBTREE_FINE_ENUM_H
