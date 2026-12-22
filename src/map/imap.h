#ifndef ORDERED_MAP_IMAP_H
#define ORDERED_MAP_IMAP_H

#include <optional>

namespace map {

    template<class K, class V>
    class imap {
    public:
        typedef K key_t;
        typedef V value_t;

        virtual ~imap() = default;

        [[nodiscard]] virtual std::optional<value_t> get(const key_t &get_key) = 0;

        virtual std::optional<value_t> put(const key_t &put_key, const value_t &put_value) = 0;

        virtual std::optional<value_t> remove(const key_t &remove_key) = 0;

        virtual void init_thread([[maybe_unused]] int thread_id) {};
    };

}

#endif //ORDERED_MAP_IMAP_H
