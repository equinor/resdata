#include <cstdlib>

#include <ert/util/test_util.hpp>

#include <resdata/rd_grid.hpp>
#include <resdata/rd_file.hpp>
#include <resdata/rd_kw.hpp>
#include <resdata/rd_kw_magic.hpp>
#include <filesystem>

namespace fs = std::filesystem;

int main(int argc, char **argv) {
    fs::path case_path(argv[1]);
    std::string grid_file =
        rd::filename(case_path, FileType::EGRID, false, 0).string();
    std::string init_file =
        rd::filename(case_path, FileType::INIT, false, 0).string();
    std::string rst_file =
        rd::filename(case_path, FileType::RESTART, false, 0).string();

    rd_grid_ptr rd_grid = rd::Grid::read(grid_file);
    std::unique_ptr<rd::File> RST_file = rd::File::open(rst_file);
    std::unique_ptr<rd::File> INIT_file = rd::File::open(init_file);
    std::unique_ptr<rd::File> GRID_file = rd::File::open(grid_file);

    {
        rd::KW *actnum = GRID_file->get_kw("ACTNUM", 0);
        rd::KW *swat = RST_file->get_kw("SWAT", 0);
        rd::KW *permx = INIT_file->get_kw("PERMX", 0);
        size_t fracture_size = rd_grid->get_nactive_fracture();
        size_t matrix_size = rd_grid->get_nactive();

        test_assert_size_t_equal(fracture_size + matrix_size, swat->size());
        test_assert_size_t_equal(fracture_size + matrix_size, permx->size());

        {
            size_t gi;
            size_t matrix_index = 0;
            size_t fracture_index = 0;

            for (gi = 0; gi < rd_grid->get_global_size(); gi++) {
                if (actnum->at<int>(gi) & CELL_ACTIVE_MATRIX) {
                    test_assert_size_t_equal(*rd_grid->get_active_index1(gi),
                                             matrix_index);
                    test_assert_size_t_equal(
                        rd_grid->get_global_index1A(matrix_index), gi);
                    matrix_index++;
                }

                if (actnum->at<int>(gi) & CELL_ACTIVE_FRACTURE) {
                    test_assert_size_t_equal(
                        *rd_grid->get_active_fracture_index1(gi),
                        fracture_index);
                    test_assert_size_t_equal(
                        *rd_grid->get_global_index1F(fracture_index), gi);
                    fracture_index++;
                }
            }
        }
    }
    exit(0);
}
