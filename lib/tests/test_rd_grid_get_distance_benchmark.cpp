#include <cstddef>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#include <resdata/rd_grid.hpp>

namespace {

constexpr size_t NX = 50;
constexpr size_t NY = 50;
constexpr size_t NZ = 40;
constexpr size_t NUM_CELLS = NX * NY * NZ;

/* Few enough cells are touched that most of the grid never has its center
   asked for, as when the centers of a handful of wells' cells are queried. */
constexpr size_t NUM_SPARSE_PAIRS = 2000;

using Pairs = std::vector<std::pair<size_t, size_t>>;

rd_grid_ptr make_grid() {
    return rd::Grid::make_rectangular(NX, NY, NZ, 1.0, 1.0, 1.0, nullptr);
}

Pairs sparse_pairs() {
    std::mt19937_64 rng(42);
    std::uniform_int_distribution<size_t> pick(0, NUM_CELLS - 1);
    Pairs pairs;
    for (size_t i = 0; i < NUM_SPARSE_PAIRS; i++)
        pairs.emplace_back(pick(rng), pick(rng));
    return pairs;
}

Pairs neighbour_pairs() {
    Pairs pairs;
    for (size_t g = 0; g + 1 < NUM_CELLS; g++)
        pairs.emplace_back(g, g + 1);
    return pairs;
}

double sum_distances(rd::Grid &grid, const Pairs &pairs) {
    double sum = 0;
    for (const auto &[g1, g2] : pairs) {
        double dx, dy, dz;
        grid.get_distance(g1, g2, &dx, &dy, &dz);
        sum += dx + dy + dz;
    }
    return sum;
}

} // namespace

TEST_CASE("rd::Grid::get_distance", "[.][grid_benchmark]") {
    const Pairs sparse = sparse_pairs();
    const Pairs dense = neighbour_pairs();

    // The first query of each cell, on a freshly loaded grid.
    BENCHMARK_ADVANCED("sparse pairs, first query")
    (Catch::Benchmark::Chronometer meter) {
        std::vector<rd_grid_ptr> grids(static_cast<size_t>(meter.runs()));
        for (auto &grid : grids)
            grid = make_grid();
        meter.measure([&](int i) {
            return sum_distances(*grids[static_cast<size_t>(i)], sparse);
        });
    };

    BENCHMARK_ADVANCED("neighbour sweep, first query")
    (Catch::Benchmark::Chronometer meter) {
        std::vector<rd_grid_ptr> grids(static_cast<size_t>(meter.runs()));
        for (auto &grid : grids)
            grid = make_grid();
        meter.measure([&](int i) {
            return sum_distances(*grids[static_cast<size_t>(i)], dense);
        });
    };

    // Repeated queries of the same cells.
    auto grid = make_grid();
    BENCHMARK("sparse pairs, repeated query") {
        return sum_distances(*grid, sparse);
    };

    BENCHMARK("neighbour sweep, repeated query") {
        return sum_distances(*grid, dense);
    };
}
