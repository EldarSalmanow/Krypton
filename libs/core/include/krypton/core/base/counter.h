#ifndef KRYPTON_COUNTER_H
#define KRYPTON_COUNTER_H

#include <cstdint>
#include <span>


namespace krypton::core {

    constexpr auto AddToCounter(
        std::span<std::uint8_t> counter,
        std::uint64_t delta
    ) -> void {
        std::uint64_t carry = delta;

        for (std::uint64_t i = counter.size(); i > 0 && carry > 0; --i) {
            const auto sum = (carry & 0xFF) + counter[i - 1];
            counter[i - 1] = static_cast<std::uint8_t>(sum);
            carry = (carry >> 8) + (sum >> 8);
        }
    }

    // Add a full 64 x 64-bit product without truncating the high half for DEAL.
    constexpr auto AddCounterProduct(
        std::span<std::uint8_t> counter,
        std::uint64_t index,
        std::uint64_t delta
    ) -> void {
        constexpr std::uint64_t mask = 0xFFFFFFFF;
        const auto low = (index & mask) * (delta & mask);
        const auto middle = (index >> 32) * (delta & mask) + (low >> 32);
        const auto upper = (index & mask) * (delta >> 32) + (middle & mask);
        const auto high = (index >> 32) * (delta >> 32) + (middle >> 32) + (upper >> 32);
        AddToCounter(counter, (upper << 32) | (low & mask));
        if (counter.size() > 8) {
            AddToCounter(counter.first(counter.size() - 8), high);
        }
    }

} // namespace krypton::core

#endif //KRYPTON_COUNTER_H
