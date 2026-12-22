#ifndef ORDERED_MAP_RBTREE_COARSE_ENUM_H
#define ORDERED_MAP_RBTREE_COARSE_ENUM_H

namespace map::rbtree::coarse {

    enum class Color : bool {
        RED, BLACK
    };

    Color operator!(const Color &color) {
        return color == Color::RED ? Color::BLACK : Color::RED;
    }

    enum class Direction : bool {
        LEFT, RIGHT
    };

    Direction operator!(const Direction &direction) {
        return direction == Direction::LEFT ? Direction::RIGHT : Direction::LEFT;
    }

}

#endif //ORDERED_MAP_RBTREE_COARSE_ENUM_H
