#ifndef KRYPTON_ROUND_FUNCTION_H
#define KRYPTON_ROUND_FUNCTION_H

#include <cstdint>
#include <span>


namespace krypton::core {

    class IRoundFunction {
    public:
        virtual ~IRoundFunction() = default;

    public:
        virtual auto ProcessBlock(
            std::span<const std::uint8_t> input_block,
            std::span<const std::uint8_t> round_key,
            std::span<std::uint8_t> output_block
        ) const -> void = 0;
    };

} // namespace krypton::core

#endif //KRYPTON_ROUND_FUNCTION_H
