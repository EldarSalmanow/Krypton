#ifndef KRYPTON_CORE_MATH_H
#define KRYPTON_CORE_MATH_H

#include <boost/multiprecision/cpp_int.hpp>

#include <span>
#include <vector>


namespace krypton::core {

    using BigInt = boost::multiprecision::cpp_int;

}

namespace krypton::core::math {

    auto DistinctPrimeFactors(
        BigInt n
    ) -> std::vector<BigInt>;

    auto EulerFunction(
        const BigInt &n
    ) -> BigInt;

    auto JacobiSymbol(
        BigInt a,
        BigInt n
    ) -> std::int32_t;

    auto PowMod(
        BigInt a,
        BigInt n,
        const BigInt &m
    ) -> BigInt;

    auto IsEven(
        const BigInt &n
    ) -> bool;

    auto GenerateRandomInRange(
        const BigInt &min,
        const BigInt &max
    ) -> BigInt;

    auto GenerateRandomOdd(
        std::size_t bits
    ) -> BigInt;

    auto EncodeBigEndian(
        const BigInt &value,
        std::size_t size
    ) -> std::vector<std::uint8_t>;

    auto DecodeBigEndian(
        std::span<const std::uint8_t> bytes
    ) -> BigInt;

}

#endif //KRYPTON_CORE_MATH_H
