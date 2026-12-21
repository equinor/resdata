#include <cstdlib>

#include <ert/util/test_util.hpp>
#include <ert/util/test_work_area.hpp>

#include <resdata/rd_grid.hpp>
#include <resdata/rd_kw.hpp>
#include <resdata/rd_file.hpp>
#include <resdata/rd_util.hpp>

void test_EGRID(const char *filename, UnitSystem unit_system) {
    rd_grid_ptr grid = rd::Grid::make_rectangular(4, 4, 2, 1, 1, 1, nullptr);
    grid->fwrite_EGRID(filename, unit_system);

    rd_grid_ptr grid2 = rd::Grid::read(filename);
    test_assert_true(grid2->get_unit_system() == unit_system);
}

void test_GRID(const char *filename, UnitSystem unit_system) {
    rd_grid_ptr grid = rd::Grid::make_rectangular(4, 4, 2, 1, 1, 1, nullptr);
    grid->fwrite_GRID2(filename, unit_system);

    rd_grid_ptr grid2 = rd::Grid::read(filename);
    test_assert_true(grid2->get_unit_system() == unit_system);
}

int main(int argc, char **argv) {
    rd::util::TestArea ta("grid_unit_system");

    test_EGRID("METRIC.EGRID", UnitSystem::METRIC);
    test_EGRID("FIELD.EGRID", UnitSystem::FIELD);
    test_GRID("METRIC.GRID", UnitSystem::METRIC);
    test_GRID("FIELD.GRID", UnitSystem::FIELD);
}
