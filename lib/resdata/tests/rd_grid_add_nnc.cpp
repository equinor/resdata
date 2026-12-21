#include <cstdlib>
#include <vector>

#include <vector>

#include <ert/util/test_util.hpp>
#include <ert/util/util.hpp>
#include <ert/util/test_work_area.hpp>

#include <resdata/rd_grid.hpp>
#include <resdata/nnc_info.hpp>
#include <resdata/nnc_vector.hpp>
#include <resdata/rd_util.hpp>

void verify_simple_nnc(const rd::Grid *grid) {
    test_assert_not_NULL(grid->get_cell_nnc_info1(5));
    test_assert_not_NULL(grid->get_cell_nnc_info1(8));

    // Cell 5:
    {
        const nnc_info_type *nnc_info = grid->get_cell_nnc_info1(5);
        const nnc_vector_type *nnc_vector = nnc_info_iget_vector(nnc_info, 0);
        test_assert_size_t_equal(2, nnc_vector_get_size(nnc_vector));
        test_assert_size_t_equal(6, nnc_vector_iget_grid_index(nnc_vector, 0));
        test_assert_size_t_equal(7, nnc_vector_iget_grid_index(nnc_vector, 1));

        test_assert_size_t_equal(0, nnc_vector_iget_nnc_index(nnc_vector, 0));
        test_assert_size_t_equal(1, nnc_vector_iget_nnc_index(nnc_vector, 1));
    }

    // Cell 8:
    {
        const nnc_info_type *nnc_info = grid->get_cell_nnc_info1(8);
        const nnc_vector_type *nnc_vector = nnc_info_iget_vector(nnc_info, 0);
        test_assert_size_t_equal(1, nnc_vector_get_size(nnc_vector));
        test_assert_size_t_equal(9, nnc_vector_iget_grid_index(nnc_vector, 0));
        test_assert_size_t_equal(2, nnc_vector_iget_nnc_index(nnc_vector, 0));
    }
}

void simple_test() {
    rd_grid_ptr grid0 =
        rd::Grid::make_rectangular(10, 10, 10, 1, 1, 1, nullptr);
    grid0->add_self_nnc(5, 6, 0);
    grid0->add_self_nnc(5, 7, 1);
    grid0->add_self_nnc(8, 9, 2);

    verify_simple_nnc(grid0.get());
    {
        rd::util::TestArea ta("simple_nnc");
        grid0->fwrite_EGRID("TEST.EGRID", UnitSystem::METRIC);
        rd_grid_ptr grid1 = rd::Grid::read("TEST.EGRID");

        verify_simple_nnc(grid1.get());
    }
}

void overwrite_test() {
    rd_grid_ptr grid0 =
        rd::Grid::make_rectangular(10, 10, 10, 1, 1, 1, nullptr);

    /*
     This first list of nnc will be overwritten, and will not survive
     the serialization to disk.
  */

    grid0->add_self_nnc(1, 2, 0);
    grid0->add_self_nnc(1, 3, 1);
    grid0->add_self_nnc(1, 4, 2);

    grid0->add_self_nnc(5, 6, 0);
    grid0->add_self_nnc(5, 7, 1);
    grid0->add_self_nnc(8, 9, 2);

    verify_simple_nnc(grid0.get());
    {
        rd::util::TestArea ta("overwrite");
        grid0->fwrite_EGRID("TEST.EGRID", UnitSystem::METRIC);
        rd_grid_ptr grid1 = rd::Grid::read("TEST.EGRID");

        verify_simple_nnc(grid1.get());
    }
}

void list_test() {
    rd_grid_ptr grid0 =
        rd::Grid::make_rectangular(10, 10, 10, 1, 1, 1, nullptr);
    const std::vector<size_t> g1 = {5, 5, 8};
    const std::vector<size_t> g2 = {6, 7, 9};

    for (size_t i = 0; i < g1.size(); i++)
        grid0->add_self_nnc(g1[i], g2[i], i);

    verify_simple_nnc(grid0.get());
    {
        rd::util::TestArea ta("list_test");
        grid0->fwrite_EGRID("TEST.EGRID", UnitSystem::METRIC);
        rd_grid_ptr grid1 = rd::Grid::read("TEST.EGRID");

        verify_simple_nnc(grid1.get());
    }
}

int main(int argc, char **argv) {
    simple_test();
    list_test();
    overwrite_test();
    exit(0);
}
