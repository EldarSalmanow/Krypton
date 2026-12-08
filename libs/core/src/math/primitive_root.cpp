#include <krypton/core/math/primitive_root.h>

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

    auto PrimitiveRootService::HasPrimitiveRoots(
        BigInt n
    ) const -> bool {
        if (n < 2) {
            throw std::runtime_error("[ERROR] The modulus must be at least 2!");
        }

        if (n == 2 || n == 4) {
            return true;
        }

        if (n % 4 == 0) {
            return false;
        }

        if (IsEven(n)) {
            n /= 2;
        }

        return DistinctPrimeFactors(n).size() == 1;
    }

    auto PrimitiveRootService::CountPrimitiveRoots(
        BigInt n
    ) const -> BigInt {
        if (n < 2) {
            return 0; // throw exception?
        }

        if (!HasPrimitiveRoots(n)) {
            return 0;
        }

        const auto phi_n = EulerFunction<detail::EulerFunctionMATImpl>(n);

        const auto phi_phi_n = EulerFunction<detail::EulerFunctionMATImpl>(phi_n);

        return phi_phi_n;
    }

    auto PrimitiveRootService::CountPrimitiveRoots(
        const BigInt &n,
        const BigInt &phi_n,
        std::span<const BigInt> phi_n_factors
    ) const -> BigInt {
        if (n < 2) {
            return 0; // throw exception?
        }

        // phi(n) == n - 1 для простого модуля.
        if (phi_n != n - 1 && !HasPrimitiveRoots(n)) {
            return 0;
        }

        BigInt count = phi_n;
        for (const auto &p : phi_n_factors) {
            count -= count / p;
        }

        return count;
    }

    auto PrimitiveRootService::IsPrimitiveRoot(
        BigInt g,
        BigInt n
    ) const -> bool {
        if (n < 2) {
            return false; // throw exception?
        }

        if (!HasPrimitiveRoots(n)) {
            return false;
        }

        const auto phi_n = EulerFunction<detail::EulerFunctionMATImpl>(n);

        return IsPrimitiveRoot(g, n, phi_n, DistinctPrimeFactors(phi_n));
    }

    auto PrimitiveRootService::IsPrimitiveRoot(
        BigInt g,
        const BigInt &n,
        const BigInt &phi_n,
        std::span<const BigInt> phi_n_factors
    ) const -> bool {
        if (n < 2) {
            return false; // throw exception?
        }

        g %= n;

        if (g < 0) {
            g += n;
        }

        if (PowMod(g, phi_n, n) != 1) {
            return false;
        }

        for (const auto &p : phi_n_factors) {
            if (PowMod(g, phi_n / p, n) == 1) {
                return false;
            }
        }

        return true;
    }

    auto PrimitiveRootService::FindFirstPrimitiveRoot(
        BigInt n
    ) const -> std::optional<BigInt> {
        if (n < 2) {
            return std::nullopt; // throw exception?
        }

        if (!HasPrimitiveRoots(n)) {
            return std::nullopt;
        }

        const auto phi_n = EulerFunction<detail::EulerFunctionMATImpl>(n);

        return FindFirstPrimitiveRoot(n, phi_n, DistinctPrimeFactors(phi_n));
    }

    auto PrimitiveRootService::FindFirstPrimitiveRoot(
        const BigInt &n,
        const BigInt &phi_n,
        std::span<const BigInt> phi_n_factors
    ) const -> std::optional<BigInt> {
        if (n < 2 || (phi_n != n - 1 && !HasPrimitiveRoots(n))) {
            return std::nullopt;
        }

        for (BigInt g = 1; g < n; ++g) {
            if (IsPrimitiveRoot(g, n, phi_n, phi_n_factors)) {
                return g;
            }
        }

        return std::nullopt;
    }

    auto PrimitiveRootService::FindAllPrimitiveRoots(
        BigInt n
    ) const -> std::vector<BigInt> {
        if (n < 2) {
            return {}; // throw exception?
        }

        if (!HasPrimitiveRoots(n)) {
            return {};
        }

        const auto phi_n = EulerFunction<detail::EulerFunctionMATImpl>(n);

        return FindAllPrimitiveRoots(n, phi_n, DistinctPrimeFactors(phi_n));
    }

    auto PrimitiveRootService::FindAllPrimitiveRoots(
        const BigInt &n,
        const BigInt &phi_n,
        std::span<const BigInt> phi_n_factors
    ) const -> std::vector<BigInt> {
        const auto root = FindFirstPrimitiveRoot(n, phi_n, phi_n_factors);

        if (!root) {
            return {};
        }

        std::vector<BigInt> roots;
        const BigInt &g = root.value();

        BigInt power = 1;
        for (BigInt i = 0; i < phi_n; ++i) {
            bool coprime = true;

            for (const auto &p : phi_n_factors) {
                if (i % p == 0) {
                    coprime = false;

                    break;
                }
            }

            if (coprime) {
                roots.push_back(power);
            }

            power = power * g % n;
        }

        return roots;
    }

}
