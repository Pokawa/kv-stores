#ifndef STRUCTS_MEMORY_GARBAGE_COLLECTOR_HPP
#define STRUCTS_MEMORY_GARBAGE_COLLECTOR_HPP

#include <cstddef>
#include <mutex>
#include <set>
#include <tuple>

#include "readers_manager.hpp"

namespace memory::epochgc {

    template<class garbage_t, bool c_style = false>
    class garbage_collector {
    public:
        void retire(garbage_t *garbage) {
            auto version_number = readers_manager::generate_version();
            auto oldest_snapshot = readers_manager::get_oldest_snapshot();
            auto modulo = version_number % amount;

            std::lock_guard lock(mutex_[modulo]);
            auto &trash = trash_[modulo];
            trash.emplace(version_number, garbage);
            while (!trash.empty() && trash.begin()->first < oldest_snapshot) {
                auto *trash_ptr = trash.begin()->second;
                if (c_style)
                    std::free(trash_ptr);
                else
                    delete trash_ptr;
                trash.erase(trash.begin());
            }

        }

        std::size_t size() {
            std::size_t sum = 0;
            for (std::size_t i = 0; i < amount; ++i) {
                std::lock_guard lock(mutex_[i]);
                sum += trash_[i].size();
            }
            return sum;
        }

        void flush() {
            for (std::size_t i = 0; i < amount; ++i) {
                std::lock_guard lock(mutex_[i]);
                for (auto [version, address]: trash_[i])
                    free(address);
            }
        }

    private:
        static constexpr std::size_t amount = 4;
        std::set<std::pair<readers_manager::version_t, garbage_t *>> trash_[amount];
        std::mutex mutex_[amount];
    };


}
#endif  // STRUCTS_MEMORY_GARBAGE_COLLECTOR_HPP
