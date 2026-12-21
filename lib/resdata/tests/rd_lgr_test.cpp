#include <cstdlib>

#include <string>

#include <ert/util/util.hpp>
#include <ert/util/test_util.hpp>

#include <resdata/rd_grid.hpp>
#include <resdata/rd_file.hpp>
#include <resdata/rd_kw_magic.hpp>

int main(int argc, char **argv) {
    const char *grid_file = argv[1];
    rd_grid_ptr rd_grid = rd::Grid::read(grid_file);
    auto rd_file = rd::File::open(grid_file);

    rd_grid->test_lgr_consistency();

    if (rd_file->num_named_kw(COORD_KW))
        test_assert_size_t_equal(rd_file->num_named_kw(COORD_KW) - 1,
                                 rd_grid->get_num_lgr());
    exit(0);
}
