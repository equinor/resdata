#include <cstddef>
#include <filesystem>
#include <numeric>
#include <random>
#include <string>
#include <vector>

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#include <resdata/rd_grid.hpp>

#include "grid_fixtures.hpp"

namespace {

constexpr size_t NX = 128;
constexpr size_t NY = 64;
constexpr size_t NZ = 64;
constexpr size_t NUM_CELLS = NX * NY * NZ;
constexpr size_t NUM_QUERIES = 100000;

std::vector<size_t> random_cells(size_t modulus = 1, size_t remainder = 0) {
    std::mt19937_64 rng(7);
    std::uniform_int_distribution<size_t> pick(0, NUM_CELLS / modulus - 1);
    std::vector<size_t> cells;
    for (size_t i = 0; i < NUM_QUERIES; i++)
        cells.push_back(pick(rng) * modulus + remainder);
    return cells;
}

std::vector<size_t> all_cells() {
    std::vector<size_t> cells(NUM_CELLS);
    std::iota(cells.begin(), cells.end(), 0);
    return cells;
}

size_t sum_active_indices(const rd::Grid &grid,
                          const std::vector<size_t> &cells) {
    size_t sum = 0;
    for (size_t g : cells)
        sum += grid.get_active_index1(g).value_or(0);
    return sum;
}

size_t sum_global_indices(const rd::Grid &grid,
                          const std::vector<size_t> &active) {
    size_t sum = 0;
    for (size_t a : active)
        sum += grid.get_global_index1A(a);
    return sum;
}

/** Small coarse groups (2x2x1 cells) covering all but the last two columns
    of the grid, so that the last cell of each row follows 30 coarse cells. */
rd_grid_ptr many_coarse_groups(const std::vector<int> &actnum) {
    std::vector<int> corsnum(NUM_CELLS, 0);
    for (size_t k = 0; k < NZ; k++)
        for (size_t j = 0; j < NY; j++)
            for (size_t i = 0; i < NX - 2; i++)
                corsnum[i + j * NX + k * NX * NY] =
                    1 + static_cast<int>((i / 2) + (j / 2) * (NX / 2) +
                                         k * (NX / 2) * (NY / 2));
    auto path = std::filesystem::temp_directory_path() / "rank_bench.EGRID";
    write_egrid_with_coarse_groups(path, NX, NY, NZ, corsnum.data(),
                                   actnum.data());
    auto grid = rd::Grid::read(path.string());
    std::filesystem::remove(path);
    return grid;
}

/** The last cell of every row: not coarse, but preceded by coarse cells. */
std::vector<size_t> row_end_cells() {
    std::mt19937_64 rng(5);
    std::uniform_int_distribution<size_t> pick(0, NY * NZ - 1);
    std::vector<size_t> cells;
    for (size_t i = 0; i < NUM_QUERIES; i++)
        cells.push_back(NX - 1 + NX * pick(rng));
    return cells;
}

} // namespace

TEST_CASE("active index lookup", "[.][rank_benchmark]") {
    std::vector<int> all_active(NUM_CELLS, 1);
    std::vector<int> every_other(NUM_CELLS);
    for (size_t g = 0; g < NUM_CELLS; g++)
        every_other[g] = (g % 2 == 0);

    auto plain =
        rd::Grid::make_rectangular(NX, NY, NZ, 1, 1, 1, every_other.data());
    auto coarse = many_coarse_groups(all_active);
    REQUIRE(coarse->have_coarse_cells());

    const auto sequential = all_cells();
    const auto random = random_cells();
    // Active cell at the end of a block of 32, the worst case for the scan.
    const auto block_end = random_cells(32, 30);
    const auto row_end = row_end_cells();

    BENCHMARK("plain, all cells in order") {
        return sum_active_indices(*plain, sequential);
    };
    BENCHMARK("plain, random cells") {
        return sum_active_indices(*plain, random);
    };
    BENCHMARK("plain, random last-active-in-block cells") {
        return sum_active_indices(*plain, block_end);
    };
    BENCHMARK("coarse, all cells in order") {
        return sum_active_indices(*coarse, sequential);
    };
    BENCHMARK("coarse, random cells") {
        return sum_active_indices(*coarse, random);
    };
    BENCHMARK("coarse, random row-end cells (30 coarse cells before)") {
        return sum_active_indices(*coarse, row_end);
    };
}

TEST_CASE("global index lookup", "[.][rank_benchmark]") {
    std::vector<int> all_active(NUM_CELLS, 1);
    std::vector<int> every_other(NUM_CELLS);
    for (size_t g = 0; g < NUM_CELLS; g++)
        every_other[g] = (g % 2 == 0);

    auto plain =
        rd::Grid::make_rectangular(NX, NY, NZ, 1, 1, 1, every_other.data());
    auto coarse = many_coarse_groups(all_active);

    auto sequential_active = [](const rd::Grid &grid) {
        std::vector<size_t> v(grid.get_nactive());
        std::iota(v.begin(), v.end(), 0);
        return v;
    };
    auto random_active = [](const rd::Grid &grid) {
        std::mt19937_64 rng(11);
        std::uniform_int_distribution<size_t> pick(0, grid.get_nactive() - 1);
        std::vector<size_t> v;
        for (size_t i = 0; i < NUM_QUERIES; i++)
            v.push_back(pick(rng));
        return v;
    };
    const auto plain_seq = sequential_active(*plain);
    const auto plain_rand = random_active(*plain);
    const auto coarse_seq = sequential_active(*coarse);
    const auto coarse_rand = random_active(*coarse);

    BENCHMARK("plain, all active in order") {
        return sum_global_indices(*plain, plain_seq);
    };
    BENCHMARK("plain, random active") {
        return sum_global_indices(*plain, plain_rand);
    };
    BENCHMARK("coarse, all active in order") {
        return sum_global_indices(*coarse, coarse_seq);
    };
    BENCHMARK("coarse, random active") {
        return sum_global_indices(*coarse, coarse_rand);
    };
}
