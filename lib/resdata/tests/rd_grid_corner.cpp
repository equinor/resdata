#include <cstdlib>
#include <stdexcept>

#include <ert/util/test_util.hpp>

#include <resdata/rd_grid.hpp>

void test_invalid(rd::Grid *grid) {
    test_assert_throw(grid->get_corner_xyz(10, 10, 11), std::out_of_range);
}

void test_OK(const rd::Grid *grid) {
    double x8[8];
    double y8[8];
    double z8[8];

    {
        const auto [x, y, z] = grid->get_corner_xyz(0, 0, 0);
        test_assert_double_equal(x, 0);
        test_assert_double_equal(y, 0);
        test_assert_double_equal(z, 0);
    }

    {
        const auto [x, y, z] = grid->get_corner_xyz(4, 5, 6);
        test_assert_double_equal(x, 4);
        test_assert_double_equal(y, 5);
        test_assert_double_equal(z, 6);
    }

    {
        const auto [x, y, z] = grid->get_corner_xyz(10, 10, 10);
        test_assert_double_equal(x, 10);
        test_assert_double_equal(y, 10);
        test_assert_double_equal(z, 10);
    }

    grid->export_cell_corners1(456, x8, y8, z8);
    for (int i = 0; i < 8; i++) {
        const auto [x, y, z] = grid->get_cell_corner_xyz1(456, i);
        test_assert_double_equal(x, x8[i]);
        test_assert_double_equal(y, y8[i]);
        test_assert_double_equal(z, z8[i]);
    }
}

int main(int argc, char **argv) {
    rd_grid_ptr grid = rd::Grid::make_rectangular(10, 10, 10, 1, 1, 1, nullptr);

    test_invalid(grid.get());
    test_OK(grid.get());
    exit(0);
}
