#ifndef KRYPTON_KEY_EXPANDER_H
#define KRYPTON_KEY_EXPANDER_H

#include <cstdint>
#include <span>
#include <vector>


namespace krypton::core {

    class IKeyExpander {
    public:
        virtual ~IKeyExpander() = default;

    public:
        virtual auto ExpandKey(
            std::span<const std::uint8_t> base_key
        ) const -> std::vector<std::vector<std::uint8_t>> = 0;
    };

} // namespace krypton::core

#endif //KRYPTON_KEY_EXPANDER_H
