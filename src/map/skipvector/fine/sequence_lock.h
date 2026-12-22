#pragma once

#include <atomic>
#include <cstdint>

namespace map::skipvector::fine {

    class sequence_lock {
    public:
        explicit sequence_lock(bool is_orphan = false) : value(is_orphan ? ORPHAN_MASK : 0) {}

        [[nodiscard]] inline std::uint64_t sequence_number() const {
            return to_sequence_number(value.load());
        }

        [[nodiscard]] inline bool is_locked() const {
            return value.load(std::memory_order_acquire) & LOCKED_MASK;
        }

        [[nodiscard]] inline bool is_orphan() const {
            return value.load(std::memory_order_acquire) & ORPHAN_MASK;
        }

        [[nodiscard]] inline bool is_frozen() const {
            return value.load(std::memory_order_acquire) & FROZEN_MASK;
        }

        [[nodiscard]] inline bool verify(std::uint64_t sequence_number) const {
            return (value.load(std::memory_order_acquire) & SEQUENCE_AND_LOCKED_MASK) ==
                   (sequence_number << 1);
        }

        inline std::uint64_t acquire() {
            std::uint64_t curr_value;
            do {
                curr_value = value.load(std::memory_order_relaxed);
            } while (curr_value & LOCKED_MASK ||
                     !value.compare_exchange_strong(curr_value, curr_value + 1,
                                                    std::memory_order_release,
                                                    std::memory_order_relaxed));
            return to_sequence_number(curr_value);
        }

        // assumes lock is locked, doesn't verify that
        inline void release() { ++value; }

        inline bool try_upgrade(std::uint64_t sequence_number) {
            std::uint64_t curr_value = value.load(std::memory_order_acquire);
            if (curr_value & LOCKED_MASK ||
                    to_sequence_number(curr_value) != sequence_number) {
                return false;
            }
            return value.compare_exchange_strong(curr_value, curr_value + 1,
                                                 std::memory_order_release,
                                                 std::memory_order_relaxed);
        }

        inline bool try_freeze() {
            std::uint64_t curr_value = value.load(std::memory_order_relaxed);
            if (curr_value & FROZEN_MASK) {
                return false;
            }
            return value.compare_exchange_strong(curr_value, curr_value | FROZEN_MASK,
                                                 std::memory_order_release,
                                                 std::memory_order_relaxed);
        }

        inline void thaw() { value &= ~FROZEN_MASK; }

        inline void release_and_thaw() {
            release();
            thaw();
        }

        inline void make_orphan() {
            std::uint64_t curr_value;
            do {
                curr_value = value.load(std::memory_order_relaxed);
            } while (!value.compare_exchange_strong(
                    curr_value, curr_value | ORPHAN_MASK, std::memory_order_release,
                    std::memory_order_relaxed));
        }

    private:
        static inline std::uint64_t to_sequence_number(std::uint64_t value) {
            return (value & SEQUENCE_NUMBER_MASK) >> 1;
        }

        static constexpr std::uint64_t SEQUENCE_NUMBER_MASK = (1ull << 62) - 2;
        static constexpr std::uint64_t LOCKED_MASK = 1ull;
        static constexpr std::uint64_t ORPHAN_MASK = 1ull << 63;
        static constexpr std::uint64_t FROZEN_MASK = 1ull << 62;
        static constexpr std::uint64_t SEQUENCE_AND_LOCKED_MASK = (1ull << 62) - 1;

        std::atomic_uint64_t value;
    };

}