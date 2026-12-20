#include <cstdlib>

#include <ert/util/test_util.hpp>

#include <resdata/rd_grid.hpp>

int main(int argc, char **argv) {
    rd_grid_ptr grid = read_grid(argv[1]);

    int num_lgr = grid->get_num_lgr();
    int lgr_index;
    for (lgr_index = 0; lgr_index < num_lgr; lgr_index++) {
        rd_grid_type *lgr_from_index = grid->iget_lgr(lgr_index);
        int lgr_nr = lgr_from_index->get_lgr_nr();
        rd_grid_type *lgr_from_nr = grid->get_lgr_from_lgr_nr(lgr_nr);

        test_assert_ptr_equal(lgr_from_index, lgr_from_nr);

        test_assert_string_equal(grid->get_lgr_name(lgr_nr),
                                 grid->iget_lgr_name(lgr_index));
        printf("Grid[%d:%d] : %s \n", lgr_index, lgr_nr,
               grid->iget_lgr_name(lgr_index));
    }
    exit(0);
}
