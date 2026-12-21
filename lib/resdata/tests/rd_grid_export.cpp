#include <cstdlib>

#include <string>
#include <vector>

#include <ert/util/test_util.hpp>
#include <ert/util/test_work_area.hpp>

#include <resdata/rd_grid.hpp>
#include <resdata/rd_kw.hpp>
#include <resdata/rd_file.hpp>

void export_actnum(const rd::Grid *rd_grid, rd::File *rd_file) {
    rd::KW *actnum_kw = rd_file->get_kw("ACTNUM", 0);
    std::vector<int> actnum(actnum_kw->size());

    rd_grid->init_actnum_data(actnum.data());
    for (size_t i = 0; i < actnum_kw->size(); i++)
        test_assert_int_equal(actnum[i], actnum_kw->at<int>(i));
}

void export_coord(const rd::Grid *grid, rd::File *rd_file) {
    rd::KW *coord_kw = rd_file->get_kw("COORD", 0);
    test_assert_true(coord_kw->size() == grid->get_coord_size());
    {
        const size_t coord_size = grid->get_coord_size();
        std::vector<float> coord_float(coord_size);

        grid->init_coord_data(coord_float.data());
    }
}

void export_zcorn(const rd::Grid *grid, rd::File *rd_file) {
    rd::KW *zcorn_kw = rd_file->get_kw("ZCORN", 0);
    test_assert_true(zcorn_kw->size() == grid->get_zcorn_size());
    {
        const size_t zcorn_size = grid->get_zcorn_size();
        std::vector<float> zcorn_float(zcorn_size);

        grid->init_zcorn_data(zcorn_float.data());

        for (size_t i = 0; i < zcorn_size; i++) {
            test_assert_float_equal(zcorn_float[i], zcorn_kw->at<float>(i));
        }
    }
}

void export_mapaxes(const rd::Grid *grid, rd::File *rd_file) {
    if (rd_file->has_kw("MAPAXES")) {
        rd::KW *mapaxes_kw = rd_file->get_kw("MAPAXES", 0);
        test_assert_true(grid->use_mapaxes());
        test_assert_size_t_equal(mapaxes_kw->size(), 6);
    }
}

int main(int argc, char **argv) {
    rd::util::TestArea ta("grid_export");
    {
        const char *test_grid = "TEST.EGRID";
        const char *grid_file;
        if (argc == 1) {
            rd_grid_ptr grid =
                rd::Grid::make_rectangular(4, 4, 2, 1, 1, 1, nullptr);
            grid_file = test_grid;
            grid->fwrite_EGRID(grid_file, UnitSystem::METRIC);
        } else
            grid_file = argv[1];

        {
            rd_grid_ptr rd_grid = rd::Grid::read(grid_file);
            if (argc == 1)
                test_assert_true(rd_grid->get_unit_system() ==
                                 UnitSystem::METRIC);
            auto rd_file = rd::File::open(grid_file);

            export_actnum(rd_grid.get(), rd_file.get());
            export_coord(rd_grid.get(), rd_file.get());
            export_zcorn(rd_grid.get(), rd_file.get());
            export_mapaxes(rd_grid.get(), rd_file.get());
        }
    }
}
