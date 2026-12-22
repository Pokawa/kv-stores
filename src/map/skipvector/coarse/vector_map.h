#pragma once

#include <cstddef>
#include <optional>
#include <array>
#include <algorithm>
#include <bitset>
#include <stdexcept>

namespace map::skipvector::coarse {

    template<class key_t, class value_t, std::size_t vector_size = 32>
    class sorted_vector_map {
    private:
        std::array<key_t, vector_size> keys;
        std::array<value_t, vector_size> values;
        std::size_t current_size{0};

    public:
        [[nodiscard]] std::size_t size() const {
            return current_size;
        }

        void clear() {
            current_size = 0;
        }

        [[nodiscard]] const key_t &get_minimal() const {
            if (size() == 0)
                throw std::out_of_range("map is empty");

            return *keys.begin();
        }

        [[nodiscard]] const key_t &get_maximal() const {
            if (size() == 0)
                throw std::out_of_range("map is empty");

            return *(keys.begin() + size() - 1);
        }

        [[nodiscard]] bool contains(const key_t &key) const {
            auto keys_begin = keys.begin();
            auto keys_end = keys.begin() + current_size;

            return std::binary_search(keys_begin, keys_end, key);
        }

        std::optional<value_t> get(const key_t &key) const {
            auto keys_begin = keys.begin();
            auto keys_end = keys.begin() + current_size;

            auto *position = std::lower_bound(keys_begin, keys_end, key);
            if (position == keys_end or *position != key) return std::nullopt;
            return values[std::distance(keys_begin, position)];
        }

        const value_t& get_closest(const key_t &key) const {
            if (size() == 0)
                throw std::out_of_range("map is empty");

            auto keys_begin = keys.begin();
            auto keys_end = keys.begin() + current_size;

            auto *position = std::upper_bound(keys_begin, keys_end, key);
            auto index = std::distance(keys_begin, position) - 1;

            if (index < 0)
                throw std::out_of_range("no smaller key");

            return values[index];
        }

        std::optional<value_t> put(const key_t &key, const value_t &value) {
            if (size() >= vector_size)
                throw std::overflow_error("map is full");

            auto keys_begin = keys.begin();
            auto keys_end = keys.begin() + current_size;
            auto values_begin = values.begin();
            auto values_end = values.begin() + current_size;

            auto *key_position = std::lower_bound(keys_begin, keys_end, key);
            auto *value_position = values_begin + std::distance(keys_begin, key_position);

            if (key_position != keys_end and *key_position == key) {
                auto previous_value = std::move(*value_position);
                *value_position = value;
                return previous_value;
            }

            std::move_backward(key_position, keys_end, keys_end + 1);
            std::move_backward(value_position, values_end, values_end + 1);
            ++current_size;

            *key_position = key;
            *value_position = value;
            return std::nullopt;
        }

        void put(key_t *key_iter, value_t *value_iter, std::size_t count) {
            if (size() >= vector_size)
                throw std::overflow_error("map is full");

            auto keys_begin = keys.begin();
            auto keys_end = keys.begin() + current_size;
            auto values_begin = values.begin();
            auto values_end = values.begin() + current_size;

            auto *key_position = std::lower_bound(keys_begin, keys_end, *key_iter);
            auto *value_position = values_begin + std::distance(keys_begin, key_position);

            std::move_backward(key_position, keys_end, keys_end + count);
            std::move_backward(value_position, values_end, values_end + count);

            current_size += count;
            while (count-- > 0) {
                *(key_position++) = std::move(*(key_iter++));
                *(value_position++) = std::move(*(value_iter++));
            }
        }

        std::optional<value_t> remove(const key_t &key) {
            auto keys_begin = keys.begin();
            auto keys_end = keys.begin() + current_size;
            auto values_begin = values.begin();
            auto values_end = values.begin() + current_size;

            auto *key_position = std::lower_bound(keys_begin, keys_end, key);
            auto *value_position = values_begin + std::distance(keys_begin, key_position);

            if (key_position == keys_end)
                return std::nullopt;

            auto removed_value = std::move(*value_position);

            std::move(key_position + 1, keys_end, key_position);
            std::move(value_position + 1, values_end, value_position);
            --current_size;

            return removed_value;
        }

        void move_to(sorted_vector_map &other, const key_t &key) {
            auto keys_begin = keys.begin();
            auto keys_end = keys.begin() + current_size;
            auto values_begin = values.begin();

            auto *key_position = std::lower_bound(keys_begin, keys_end, key);
            auto *value_position = values_begin + std::distance(keys_begin, key_position);
            auto moved_elements = std::distance(key_position, keys_end);

            if (moved_elements > 0)
                other.put(key_position, value_position, moved_elements);

            current_size -= moved_elements;
        }

        void move_to(sorted_vector_map &other) {
            move_to(other, get_minimal());
        }

    };

    template<class key_t, class value_t, std::size_t vector_size = 32>
    class unsorted_vector_map {
    private:
        std::array<key_t, vector_size> keys;
        std::array<value_t, vector_size> values;
        std::bitset<vector_size> bitmask;

    public:
        [[nodiscard]] std::size_t size() const {
            return bitmask.count();
        }

        void clear() {
            bitmask.reset();
        }

        [[nodiscard]] const key_t &get_minimal() const {
            if (size() == 0)
                throw std::out_of_range("map is empty");

            return keys[find_slot(true)];
        }

        [[nodiscard]] const key_t &get_maximal() const {
            if (size() == 0)
                throw std::out_of_range("map is empty");

            return keys[find_maximal()];
        }

        [[nodiscard]] bool contains(const key_t &key) const {
            for (auto i = find_slot(true); i < vector_size; i = find_slot(true, i + 1))
                if (keys[i] == key)
                    return true;
            return false;
        }

        std::optional<value_t> get(const key_t &key) const {
            for (auto i = find_slot(true); i < vector_size; i = find_slot(true, i + 1))
                if (keys[i] == key)
                    return values[i];
            return std::nullopt;
        }

        const value_t& get_closest(const key_t &key) const {
            if (size() == 0)
                throw std::out_of_range("map is empty");

            auto index = -1;
            for (auto i = find_slot(true); i < vector_size; i = find_slot(true, i + 1)) {
                if (keys[i] == key)
                    return values[i];
                if (keys[i] < key and (index == -1 or keys[index] < keys[i]))
                    index = i;
            }

            if (index < 0)
                throw std::out_of_range("no smaller key");

            return values[index];
        }

        std::optional<value_t> put(const key_t &key, const value_t &value) {
            for (auto i = find_slot(true); i < vector_size; i = find_slot(true, i + 1))
                if (keys[i] == key) {
                    auto previous_value = std::move(values[i]);
                    values[i] = value;
                    return previous_value;
                }

            if (size() >= vector_size)
                throw std::overflow_error("map is full");

            if (size() > 0 and key < get_minimal()) {
                auto free_index = find_slot(false);
                auto minimal_index = find_slot(true);
                keys[free_index] = std::move(keys[minimal_index]);
                values[free_index] = std::move(values[minimal_index]);
                bitmask.set(free_index);
                bitmask.reset(minimal_index);
            }

            auto free_index = find_slot(false);
            keys[free_index] = key;
            values[free_index] = value;
            bitmask.set(free_index);

            return std::nullopt;
        }

        std::optional<value_t> remove(const key_t &key) {
            auto minimal = find_slot(true);
            for (auto i = minimal; i < vector_size; i = find_slot(true, i + 1))
                if (keys[i] == key) {
                    auto value = std::move(values[i]);
                    bitmask.reset(i);

                    // if removing minimal
                    if (i == minimal and size() > 0) {
                        auto new_minimal = find_minimal();
                        keys[i] = std::move(keys[new_minimal]);
                        values[i] = std::move(values[new_minimal]);
                        bitmask.set(i);
                        bitmask.reset(new_minimal);
                    }

                    return value;
                }

            return std::nullopt;
        }

        void move_to(unsorted_vector_map &other, const key_t &key) {
            for (auto i = find_slot(true), j = other.find_slot(false); i < vector_size; i = find_slot(true, i + 1))
                if (keys[i] >= key) {
                    other.keys[j] = std::move(keys[i]);
                    other.values[j] = std::move(values[i]);
                    other.bitmask.set(j);
                    bitmask.reset(i);

                    j = other.find_slot(false, j + 1);
                }
        }

        void move_to(unsorted_vector_map &other) {
            move_to(other, get_minimal());
        }

    private:
        [[nodiscard]] std::size_t find_slot(bool value, std::size_t start_pos = 0) const {
            while (start_pos < vector_size and bitmask.test(start_pos) != value)
                ++start_pos;
            return start_pos;
        }

        [[nodiscard]] std::size_t find_minimal() const {
            auto index = find_slot(true);
            for (auto i = find_slot(true, index + 1); i < vector_size; i = find_slot(true, i + 1)) {
                if (keys[i] < keys[index])
                    index = i;
            }
            return index;
        }

        [[nodiscard]] std::size_t find_maximal() const {
            auto index = find_slot(true);
            for (auto i = find_slot(true, index + 1); i < vector_size; i = find_slot(true, i + 1)) {
                if (keys[i] > keys[index])
                    index = i;
            }
            return index;
        }
    };
}