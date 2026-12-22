#ifndef STRUCTS_MEMORY_READERS_MANAGER_HPP
#define STRUCTS_MEMORY_READERS_MANAGER_HPP

#include <algorithm>
#include <atomic>
#include <mutex>
#include <shared_mutex>
#include <vector>

namespace memory::epochgc {

    class readers_manager {
    public:
        typedef std::uint64_t version_t;
        static constexpr version_t MAX_VERSION = std::numeric_limits<version_t>::max();

    private:
        // Static variables are shared between different DB instances.
        inline static std::shared_mutex mutex;
        inline static std::vector<std::atomic<version_t> *> readers;
        inline static thread_local std::vector<version_t> local_versions;
        inline static thread_local std::atomic<version_t> min_version = 0;
        inline static thread_local version_t default_version = 0;

    public:
        static version_t generate_version() {
            unsigned int lo, hi;
            __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
            return ((std::uint64_t) hi << 32 | lo);
        }

        static version_t take_snapshot() {
            auto snapshot_number = generate_version();
            if (min_version.load(std::memory_order_relaxed) == MAX_VERSION) {
                min_version.store(snapshot_number, std::memory_order_seq_cst);
                snapshot_number = generate_version();
            }
            local_versions.push_back(snapshot_number);
            update_default();
            set_global_version(std::memory_order_release);
            add_to_global_list_if_not_present();
            return snapshot_number;
        }

        static void release_snapshot(version_t version_number) {
            local_versions.erase(std::find(std::begin(local_versions),
                                           std::end(local_versions), version_number));

            set_global_version(std::memory_order_release);
        }

        static void register_thread() {
            update_default();
            set_global_version(std::memory_order_release);

            add_to_global_list_if_not_present();

            update_default();
            set_global_version(std::memory_order_release);
        }

        static void unregister_thread() {
            std::unique_lock lock(mutex);
            default_version = 0;
            readers.erase(
                    std::find(std::begin(readers), std::end(readers), &min_version));
        }

        static bool is_thread_registered() { return default_version != 0; }

        static bool is_thread_frozen() { return default_version == MAX_VERSION; }

        static void freeze_thread() {
            default_version = MAX_VERSION;
            set_global_version(std::memory_order_release);
        }

        static void thaw_thread() {
            update_default();
            set_global_version(std::memory_order_seq_cst);
            update_default();
            set_global_version(std::memory_order_release);
        }

        static void refresh_thread() {
            update_default();
            set_global_version(std::memory_order_release);
        }

        static version_t get_oldest_snapshot() {
            version_t oldest_snapshot = MAX_VERSION;
            std::shared_lock lock(mutex);
            for (auto reader: readers) {
                auto seq = reader->load(std::memory_order_seq_cst);
                oldest_snapshot = std::min(oldest_snapshot, seq);
            }
            return oldest_snapshot;
        }

    private:
        static void add_to_global_list_if_not_present() {
            static thread_local thread_registration_control control;
        }

        struct thread_registration_control {
            thread_registration_control() {
                std::unique_lock lock(mutex);
                readers.push_back(&min_version);
            }

            ~thread_registration_control() { unregister_thread(); }
        };

        static void set_global_version(std::memory_order order) {
            auto version = local_versions.empty()
                           ? default_version
                           : std::min(default_version, local_versions.front());
            min_version.store(version, order);
        }

        static inline void update_default() { default_version = generate_version(); }
    };

}
#endif  // STRUCTS_MEMORY_READERS_MANAGER_HPP
