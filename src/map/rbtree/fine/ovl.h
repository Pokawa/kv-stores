#ifndef ORDERED_MAP_RBTREE_FINE_OVL_H
#define ORDERED_MAP_RBTREE_FINE_OVL_H

#include <mutex>
#include <atomic>

namespace map::rbtree::fine {

    class ovl : public std::mutex {
    public:
        typedef std::uint64_t version_t;
        std::atomic<version_t> version;

    private:
        static const std::uint8_t bits_before_overflow = 8;
        static const version_t unlinked_version = 0b1;
        static const version_t grow_lock_mask = 0b10;
        static const version_t shrink_lock_mask = 0b100;
        static const version_t grow_count_shift = 0b11;
        static const version_t grow_count_mask = ((0b1 << bits_before_overflow) - 1) << grow_count_shift;
        static const version_t shrink_count_shift = grow_count_shift + bits_before_overflow;
        static const std::uint64_t spin_count = 100;

    public:
        explicit ovl(version_t version_) : version(version_) {}

        void set_unlinked() {
            version = unlinked_version;
        }

        void begin_grow(const version_t &old_version) {
            version = old_version | grow_lock_mask;
        }

        void end_grow(const version_t &old_version) {
            version = old_version + (0b1 << grow_count_shift);
        }

        void begin_shrink(const version_t &old_version) {
            version = old_version | shrink_lock_mask;
        }

        void end_shrink(const version_t &old_version) {
            version = old_version + (0b1 << shrink_count_shift);
        }

        [[nodiscard]] bool is_changing() const {
            return version & (shrink_lock_mask | grow_lock_mask);
        }

        [[nodiscard]] bool is_unlinked() const {
            return version == unlinked_version;
        }

        [[nodiscard]] bool is_shrinking_or_unlinked() const {
            return version & (shrink_lock_mask | unlinked_version);
        }

        [[nodiscard]] bool has_shrunk_or_unlinked(const version_t &original_version) const {
            return (original_version ^ version) & ~(grow_lock_mask | grow_count_mask);
        }

        [[nodiscard]] bool has_changed(const version_t &original_version) const {
            return version != original_version;
        }

        [[nodiscard]] static bool is_changing(const version_t &version) {
            return version & (shrink_lock_mask | grow_lock_mask);
        }

        [[nodiscard]] static bool is_unlinked(const version_t &version) {
            return version == unlinked_version;
        }

        [[nodiscard]] static bool is_shrinking_or_unlinked(const version_t &version) {
            return version & (shrink_lock_mask | unlinked_version);
        }

        [[nodiscard]] static bool has_shrunk_or_unlinked(const version_t &version, const version_t &original_version) {
            return (original_version ^ version) & ~(grow_lock_mask | grow_count_mask);
        }

        [[nodiscard]] static bool has_changed(const version_t &version, const version_t &original_version) {
            return version != original_version;
        }

        void wait_until_change_completed(const version_t &original) {
            if (not(original & (shrink_lock_mask | grow_lock_mask)))
                return;

            for (auto tries = spin_count; tries > 0; --tries)
                if (has_changed(original))
                    return;

            std::lock_guard lock(*this);
        }
    };
}

#endif //ORDERED_MAP_RBTREE_FINE_OVL_H
