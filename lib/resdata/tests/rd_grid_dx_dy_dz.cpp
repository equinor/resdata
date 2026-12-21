#include <cstdlib>
#include <cmath>

#include <memory>
#include <string>
#include <filesystem>
#include <iostream>

#include <ert/util/test_util.hpp>

#include <resdata/rd_grid.hpp>
#include <resdata/rd_file.hpp>
#include <resdata/rd_kw.hpp>

namespace fs = std::filesystem;

double err(double a, double b) { return (a - b) / a; }

void test_dxdydz(const std::string &grid_fname, const std::string &init_fname) {
    double eps_x = 1e-4;
    double eps_y = 1e-4;
    double eps_z = 1e-3;
    rd_grid_ptr grid = rd::Grid::read(grid_fname);
    if (!grid) {
        std::cerr << "Could not open " << grid_fname << std::endl;
        exit(-1);
    }
    std::unique_ptr<rd::File> init_file;
    try {
        init_file = rd::File::open(init_fname);
    } catch (const std::ios_base::failure &e) {
        std::cerr << "Could not open " << init_fname << ": " << e.what()
                  << std::endl;
        exit(-1);
    }
    rd::KW *dx = init_file->get_kw("DX", 0);
    rd::KW *dy = init_file->get_kw("DY", 0);
    rd::KW *dz = init_file->get_kw("DZ", 0);
    for (size_t a = 0; a < grid->get_active_size(); a += 100) {
        size_t g = grid->get_global_index1A(a);

        double dxg = grid->get_cell_dx1(g);
        double dyg = grid->get_cell_dy1(g);
        double dzg = grid->get_cell_dz1(g);

        double dxi = dx->at<float>(a);
        double dyi = dy->at<float>(a);
        double dzi = dz->at<float>(a);

        double err_x = fabs(err(dxg, dxi));
        double err_y = fabs(err(dyg, dyi));
        double err_z = fabs(err(dzg, dzi));

        test_assert_true(err_x < eps_x);
        test_assert_true(err_y < eps_y);
        test_assert_true(err_z < eps_z);
    }
}

int main(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "Must give case as input" << std::endl;
        exit(-1);
    }
    const std::string rd_case = argv[1];
    fs::path grid_file = rd_case + ".EGRID";
    fs::path init_file = rd_case + ".INIT";

    if (!fs::exists(grid_file) || !fs::exists(init_file)) {
        std::cerr << "Given case " << rd_case << " without grid or init"
                  << std::endl;
        exit(-1);
    }

    test_dxdydz(grid_file.string(), init_file.string());

    exit(0);
}
