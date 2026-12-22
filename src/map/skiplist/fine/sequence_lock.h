#ifndef ORDERED_MAP_SKIPLIST_FINE_SEQUENCE_LOCK_H
#define ORDERED_MAP_SKIPLIST_FINE_SEQUENCE_LOCK_H

#include <atomic>
#include <cstdint>

namespace map::skiplist::fine {

    class sequence_lock {
    public:
        typedef std::uint64_t sequence_t;
        [[nodiscard]] inline sequence_t sequence_number() const {
            return to_sequence_number(value.load());
        }

        [[nodiscard]] inline bool is_locked() const {
            return value.load(std::memory_order_acquire) & locked_mask;
        }

        [[nodiscard]] inline bool is_frozen() const {
            return value.load(std::memory_order_acquire) & frozen_mask;
        }

        [[nodiscard]] inline bool is_marked() const {
            return value.load(std::memory_order_acquire) & marked_mask;
        }

        [[nodiscard]] inline bool verify(sequence_t sequence_number) const {
            return (value.load(std::memory_order_acquire) & sequence_and_locked_mask) ==
                   (sequence_number << 1);
        }

        inline sequence_t acquire() {
            sequence_t curr_value;
            do {
                curr_value = value.load(std::memory_order_relaxed);
            } while (curr_value & locked_mask ||
                     !value.compare_exchange_strong(curr_value, curr_value + 1,
                                                    std::memory_order_release,
                                                    std::memory_order_relaxed));
            return to_sequence_number(curr_value);
        }

        // assumes lock is locked, doesn't verify that
        inline void release() { ++value; }

        inline bool try_upgrade(sequence_t sequence_number) {
            sequence_t curr_value = value.load(std::memory_order_acquire);
            if (curr_value & locked_mask ||
                    to_sequence_number(curr_value) != sequence_number) {
                return false;
            }
            return value.compare_exchange_strong(curr_value, curr_value + 1,
                                                 std::memory_order_release,
                                                 std::memory_order_relaxed);
        }

        inline bool try_freeze() {
            sequence_t curr_value = value.load(std::memory_order_relaxed);
            if (curr_value & frozen_mask) {
                return false;
            }
            return value.compare_exchange_strong(curr_value, curr_value | frozen_mask,
                                                 std::memory_order_release,
                                                 std::memory_order_relaxed);
        }

        inline bool try_mark() {
            sequence_t curr_value = value.load(std::memory_order_relaxed);
            if (curr_value & marked_mask) {
                return false;
            }
            return value.compare_exchange_strong(curr_value, curr_value | marked_mask,
                                                 std::memory_order_release,
                                                 std::memory_order_relaxed);
        }

        inline void thaw() { value &= ~frozen_mask; }

        inline void release_and_thaw() {
            release();
            thaw();
        }

    private:
        static inline sequence_t to_sequence_number(sequence_t value) {
            return (value & sequence_number_mask) >> 1;
        }

        static constexpr sequence_t sequence_number_mask = (1ull << 62) - 2;
        static constexpr sequence_t sequence_and_locked_mask = (1ull << 62) - 1;
        static constexpr sequence_t locked_mask = 1ull;
        static constexpr std::uint64_t marked_mask = 1ull << 63;
        static constexpr sequence_t frozen_mask = 1ull << 62;

        std::atomic_uint64_t value{0};
    };

}

#endif  // ORDERED_MAP_SKIPLIST_FINE_SEQUENCE_LOCK_H
