#include <krypton/core/math/number_theory.h>

#include <krypton/core/bytes.h>

#include <iterator>
#include <stdexcept>


namespace krypton::core::math {

    auto DistinctPrimeFactors(
        BigInt n
    ) -> std::vector<BigInt> {
        std::vector<BigInt> factors;

        for (BigInt p = 2; p * p <= n; ++p) {
            if (n % p == 0) {
                factors.push_back(p);

                do {
                    n /= p;
                } while (n % p == 0);
            }
        }

        if (n > 1) {
            factors.push_back(n);
        }

        return factors;
    }

    auto EulerFunction(
        const BigInt &n
    ) -> BigInt {
        BigInt result = n;

        for (const auto &p : DistinctPrimeFactors(n)) {
            result -= result / p;
        }

        return result;
    }

    auto JacobiSymbol(
        BigInt a,
        BigInt n
    ) -> std::int32_t {
        if (n <= 0 || IsEven(n)) {
            return 0;
        }

        std::int32_t result = 1;

        a %= n;
        if (a < 0) {
            a += n;
        }

        while (a != 0) {
            while (IsEven(a)) {
                a >>= 1;

                BigInt rem = n % 8;
                if (rem == 3 || rem == 5) {
                    result = -result;
                }
            }

            std::swap(a, n);

            if ((a % 4 == 3) && (n % 4 == 3)) {
                result = -result;
            }

            a %= n;
        }

        if (n == 1) {
            return result;
        }

        return 0;
    }

    auto PowMod(
        BigInt a,
        BigInt n,
        const BigInt &m
    ) -> BigInt {
        BigInt result = 1;
        a %= m;

        while (n > 0) {
            if (!IsEven(n)) {
                result = (result * a) % m;
            }

            a = (a * a) % m;
            n >>= 1;
        }

        return result;
    }

    auto IsEven(
        const BigInt &n
    ) -> bool {
        return !(n & 1);
    }

    auto GenerateRandomInRange(
        const BigInt &min,
        const BigInt &max
    ) -> BigInt {
        const BigInt range = max - min;
        if (range < 0) {
            throw std::invalid_argument("Invalid random number range");
        }
        if (range == 0) {
            return min;
        }

        const auto bits = boost::multiprecision::msb(range) + 1;
        std::vector<std::uint8_t> bytes((bits + 7) / 8);
        const auto mask = 0xffu >> (bytes.size() * 8 - bits);
        BigInt value;
        do {
            FillRandomBytes(bytes);
            bytes.front() &= static_cast<std::uint8_t>(mask);
            value = DecodeBigEndian(bytes);
        } while (value > range);
        return min + value;
    }

    auto GenerateRandomOdd(
        std::size_t bits
    ) -> BigInt {
        if (bits == 0) {
            throw std::invalid_argument("Bit length must be positive");
        }

        const BigInt lower = BigInt(1) << (bits - 1);
        const BigInt upper = (lower << 1) - 1;

        return GenerateRandomInRange(lower, upper) | 1;
    }

    auto EncodeBigEndian(
        const BigInt &value,
        std::size_t size
    ) -> std::vector<std::uint8_t> {
        if (value < 0) {
            throw std::invalid_argument("Cannot encode a negative integer");
        }

        std::vector<std::uint8_t> bytes;

        if (value != 0) {
            boost::multiprecision::export_bits(value, std::back_inserter(bytes), 8);
        }

        if (bytes.size() > size) {
            throw std::invalid_argument("Integer does not fit the encoded size");
        }

        bytes.insert(bytes.begin(), size - bytes.size(), 0);

        return bytes;
    }

    auto DecodeBigEndian(
        std::span<const std::uint8_t> bytes
    ) -> BigInt {
        BigInt value = 0;

        if (!bytes.empty()) {
            boost::multiprecision::import_bits(value, bytes.begin(), bytes.end(), 8);
        }

        return value;
    }

}
