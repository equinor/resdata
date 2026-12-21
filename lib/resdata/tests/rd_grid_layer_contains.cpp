#include <cstdlib>

#include <ert/util/test_util.hpp>

#include <resdata/rd_grid.hpp>

void test_layer(rd::Grid *grid) {
    size_t g;

    for (g = 0; g < grid->get_global_size(); g += 25) {
        double x, y, z;
        size_t i, j, k;

        grid->get_xyz1(g, &x, &y, &z);
        grid->get_ijk1(g, &i, &j, &k);
        {
            size_t find_i, find_j;
            test_assert_true(grid->get_ij_from_xy(x, y, k, &find_i, &find_j));
            test_assert_size_t_equal(i, find_i);
            test_assert_size_t_equal(j, find_j);
        }
    }
}

int main(int argc, char **argv) {
    rd_grid_ptr grid = rd::Grid::read(argv[1]);
    test_layer(grid.get());
}
