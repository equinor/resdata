#include <ios>
#include <string>
#include <vector>

#include <ert/util/test_util.hpp>
#include <ert/util/util.hpp>
#include <ert/util/test_work_area.hpp>

#include <resdata/rd_file.hpp>
#include <resdata/rd_util.hpp>
#include <resdata/rd_grid.hpp>
#include <resdata/FortIO.hpp>
#include <resdata/rd_endian_flip.hpp>
#include <resdata/rd_kw.hpp>
#include <resdata/rd_type.hpp>

static void rd_grid_fwrite_depth(rd_grid_type *grid, ERT::FortIO &init_file,
                                 UnitSystem output_unit) {
    rd::KW depth_kw{"DEPTH", grid->get_nactive(), RD_FLOAT};
    {
        std::vector<float> &depth_ptr = depth_kw.get_vector<float>();
        for (size_t i = 0; i < grid->get_nactive(); i++)
            depth_ptr[i] = static_cast<float>(
                grid->get_cdepth1(grid->get_global_index1A(i)));
    }
    depth_kw.scale<float>(grid->output_scaling(output_unit));
    depth_kw.fwrite(init_file);
}

void test_write_depth(rd_grid_type *grid) {
    rd::util::TestArea ta("write_depth");
    {
        ERT::FortIO init_file("INIT", std::ios_base::out);
        rd_grid_fwrite_depth(grid, init_file, UnitSystem::METRIC);
    }
    {
        auto init_file = rd::File::open("INIT");
        rd::KW *depth = init_file->get_kw("DEPTH", 0);

        test_assert_size_t_equal(depth->size(), grid->get_nactive());
        for (size_t i = 0; i < grid->get_nactive(); i++)
            test_assert_double_equal(
                depth->as_double(i),
                grid->get_cdepth1(grid->get_global_index1A(i)));
    }
}

static void rd_grid_fwrite_dims(const rd_grid_type *grid,
                                ERT::FortIO &init_file,
                                UnitSystem output_unit) {
    rd::KW dx{"DX", grid->get_nactive(), RD_FLOAT};
    rd::KW dy{"DY", grid->get_nactive(), RD_FLOAT};
    rd::KW dz{"DZ", grid->get_nactive(), RD_FLOAT};
    {
        {
            std::vector<float> &dx_ptr = dx.get_vector<float>();
            std::vector<float> &dy_ptr = dy.get_vector<float>();
            std::vector<float> &dz_ptr = dz.get_vector<float>();

            for (size_t i = 0; i < grid->get_nactive(); i++) {
                dx_ptr[i] = static_cast<float>(
                    grid->get_cell_dx1(grid->get_global_index1A(i)));
                dy_ptr[i] = static_cast<float>(
                    grid->get_cell_dy1(grid->get_global_index1A(i)));
                dz_ptr[i] = static_cast<float>(
                    grid->get_cell_dz1(grid->get_global_index1A(i)));
            }
        }

        {
            float scale_factor = grid->output_scaling(output_unit);
            dx.scale<float>(scale_factor);
            dy.scale<float>(scale_factor);
            dz.scale<float>(scale_factor);
        }
    }
    dx.fwrite(init_file);
    dy.fwrite(init_file);
    dz.fwrite(init_file);
}

void test_write_dims(const rd_grid_type *grid) {
    rd::util::TestArea ta("write_dims");
    {
        ERT::FortIO init_file("INIT", std::ios_base::out);
        rd_grid_fwrite_dims(grid, init_file, UnitSystem::METRIC);
    }
    {
        auto init_file = rd::File::open("INIT");
        rd::KW *DX = init_file->get_kw("DX", 0);
        rd::KW *DY = init_file->get_kw("DY", 0);
        rd::KW *DZ = init_file->get_kw("DZ", 0);

        test_assert_size_t_equal(DX->size(), grid->get_nactive());
        test_assert_size_t_equal(DY->size(), grid->get_nactive());
        test_assert_size_t_equal(DZ->size(), grid->get_nactive());
        for (size_t i = 0; i < grid->get_nactive(); i++) {
            test_assert_double_equal(
                DX->as_double(i),
                grid->get_cell_dx1(grid->get_global_index1A(i)));
            test_assert_double_equal(
                DY->as_double(i),
                grid->get_cell_dy1(grid->get_global_index1A(i)));
            test_assert_double_equal(
                DZ->as_double(i),
                grid->get_cell_dz1(grid->get_global_index1A(i)));
        }
    }
}

rd_grid_ptr create_grid() {
    size_t nx = 10;
    size_t ny = 10;
    size_t nz = 8;
    std::vector<int> actnum(nx * ny * nz, 1);

    return make_rectangular_grid(nx, ny, nz, 1, 1, 1, actnum.data());
}

int main(int argc, char **argv) {
    {
        rd_grid_ptr grid = create_grid();

        test_write_depth(grid.get());
        test_write_dims(grid.get());
    }
}
