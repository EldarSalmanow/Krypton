#ifndef KRYPTON_PARALLEL_FOR_H
#define KRYPTON_PARALLEL_FOR_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <future>
#include <thread>
#include <vector>


namespace krypton::core {

    template <typename FunctionT>
    auto ParallelFor(
        std::uint64_t tasks_count,
        FunctionT &&function
    ) -> void {
        if (tasks_count == 0) {
            return;
        }

        const auto threads = std::min(
            tasks_count,
            std::max<std::size_t>(1, std::thread::hardware_concurrency())
        );

        if (threads <= 1) {
            for (std::size_t i = 0; i < tasks_count; ++i) {
                function(i);
            }

            return;
        }

        std::vector<std::future<void>> futures;
        futures.reserve(threads);

        const auto chunk_size = (tasks_count + threads - 1) / threads;
        for (std::size_t t = 0; t < threads; ++t) {
            futures.push_back(
                std::async(std::launch::async,
                           [t, chunk_size, tasks_count, &function]() {
                               const std::size_t start = t * chunk_size;
                               const std::size_t end = std::min(start + chunk_size, static_cast<std::size_t>(tasks_count));

                               for (std::size_t i = start; i < end; ++i) {
                                   function(i);
                               }
                           }
                )
            );
        }

        for (auto &future : futures) {
            future.get();
        }
    }

} // namespace krypton::core

#endif //KRYPTON_PARALLEL_FOR_H
