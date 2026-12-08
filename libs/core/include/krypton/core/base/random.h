#ifndef KRYPTON_RANDOM_H
#define KRYPTON_RANDOM_H

#include <cstdint>
#include <span>


namespace krypton::core {

    auto FillRandomBytes(
        std::span<std::uint8_t> bytes
    ) -> void;

} // namespace krypton::core

#endif //KRYPTON_RANDOM_H
