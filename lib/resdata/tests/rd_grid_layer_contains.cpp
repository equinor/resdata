#include <cstdlib>

#include <ert/util/test_util.hpp>

#include <resdata/rd_grid.hpp>

void test_layer(rd::Grid *grid) {
    size_t g;

    for (g = 0; g < grid->get_global_size(); g += 25) {
        const auto [x, y, z] = grid->get_xyz1(g);
        const auto [i, j, k] = grid->get_ijk1(g);
        {
            auto found = grid->get_ij_from_xy(x, y, k);
            test_assert_true(found.has_value());
            test_assert_size_t_equal(i, std::get<0>(*found));
            test_assert_size_t_equal(j, std::get<1>(*found));
        }
    }
}

int main(int argc, char **argv) {
    rd_grid_ptr grid = rd::Grid::read(argv[1]);
    test_layer(grid.get());
}
