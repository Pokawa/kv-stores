#ifndef STRUCTS_MEMORY_READER_GUARD_HPP
#define STRUCTS_MEMORY_READER_GUARD_HPP

#include "readers_manager.hpp"

namespace memory::epochgc {

    class reader_guard {
    public:
        reader_guard()
                : is_registered(readers_manager::is_thread_registered()),
                  is_frozen(readers_manager::is_thread_frozen()) {
            if (!is_registered) {
                readers_manager::register_thread();
            } else if (is_frozen) {
                readers_manager::thaw_thread();
            }
        }

        ~reader_guard() {
            if (!is_registered || is_frozen) {
                readers_manager::freeze_thread();
            }
        }

    private:
        bool is_registered, is_frozen;
    };

}

#endif  // STRUCTS_MEMORY_READER_GUARD_HPP
