/**
 * Tests for basic usage of the rd_grid.
 *
 * A "regular" grid is a rectangular corner-point grid with axis-aligned unit
 * cells and no additional features (no LGRs, no NNCs, no coarse groups, no
 * dual porosity, no MAPAXES). This is the kind of grid produced by
 * rd_grid_alloc_rectangular().
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cstddef>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <resdata/rd_grid.hpp>
#include <resdata/rd_kw.hpp>
#include <resdata/rd_kw_magic.hpp>
#include <vector>

#include "ert/util/util.hpp"
#include "detail/resdata/rd_grid_zcorn.hpp"
#include "grid_fixtures.hpp"
#include "resdata/nnc_info.hpp"
#include "resdata/nnc_vector.hpp"
#include "resdata/rd_type.hpp"
#include "resdata/rd_util.hpp"
#include "tmpdir.hpp"

TEST_CASE("Test unfractured grids", "[unittest]") {
    GIVEN("An unfractured grid") {
        auto grid = make_rectangular_grid(21, 11, 12, 1, 2, 3, NULL);

        REQUIRE(grid->get_nactive_fracture() == 0);

        THEN("It should return -1 on any fracture index") {
            size_t i = GENERATE(size_t{0}, 1, 10, 20);
            REQUIRE(!grid->get_active_fracture_index1(i));
        }
        THEN("It does not have mapaxes") {
            REQUIRE_FALSE(grid->alloc_mapaxes_kw());
        }
    }
}

TEST_CASE("rd_grid_alloc_GRDECL_kw with explicit ACTNUM", "[unittest]") {
    const size_t nx = 2, ny = 2, nz = 2;
    rd::KW coord_kw{COORD_KW, RD_GRID_COORD_SIZE(nx, ny), RD_FLOAT};
    std::vector<float> zcorn_data(RD_GRID_ZCORN_SIZE(nx, ny, nz), 0.0f);

    for (size_t j = 0; j < ny; j++) {
        for (size_t i = 0; i < nx; i++) {
            const auto fi = static_cast<float>(i);
            const auto fj = static_cast<float>(j);
            set_pillar(&coord_kw, (i + j * nx), fi, fj, -1, fi, fj, -1);
            for (size_t k = 0; k < nz; k++) {
                for (size_t c = 0; c < 4; c++) {
                    size_t zi1 = rd::grid_zcorn_index(nx, ny, i, j, k, c);
                    size_t zi2 = rd::grid_zcorn_index(nx, ny, i, j, k, c + 4);
                    zcorn_data[zi1] = static_cast<float>(k);
                    zcorn_data[zi2] = static_cast<float>(k + 1);
                }
            }
        }
    }

    rd::KW zcorn_kw{ZCORN_KW, std::move(zcorn_data)};

    const size_t size = nx * ny * nz;
    std::vector<int> actnum_data(size, 1);
    actnum_data[0] = 0;
    rd::KW actnum_kw{ACTNUM_KW, std::move(actnum_data)};

    auto grid =
        rd_grid_ptr(rd_grid_alloc_GRDECL_kw(nx, ny, nz, &zcorn_kw, &coord_kw,
                                            &actnum_kw, NULL),
                    &rd_grid_free);
    REQUIRE(grid != nullptr);
    REQUIRE(grid->get_active_size() == size - 1);
}

TEST_CASE_METHOD(Tmpdir, "Test format writing grid", "[unittest]") {
    GIVEN("A regular Grid") {
        auto rd_grid = make_rectangular_grid(5, 5, 5, 1, 1, 1, nullptr);

        WHEN("Writing that file as FEGRID") {
            auto filename = (dirname / "CASE.FEGRID");
            rd_grid->fwrite_EGRID2(filename.string().c_str(),
                                   UnitSystem::METRIC);
            THEN("It is a formatted file") {
                REQUIRE(util_fmt_bit8(filename.string().c_str()));
            }
            THEN("Reading that grid gives equal grid") {
                auto read = read_grid(filename);

                REQUIRE(rd_grid->compare(read.get(), false, false, true));
            }
        }

        THEN("Writing that file as a EGRID") {
            auto filename = (dirname / "CASE.EGRID");
            rd_grid->fwrite_EGRID2(filename.string().c_str(),
                                   UnitSystem::METRIC);
            THEN("It is an unformatted file") {
                REQUIRE(
                    !util_fmt_bit8((dirname / "CASE.EGRID").string().c_str()));
            }
            THEN("Reading that grid gives equal grid") {
                auto read = read_grid(filename);
                REQUIRE(rd_grid->compare(read.get(), false, false, true));
            }
        }
        THEN(
            "Writing that file with unknown extension is an unformatted file") {
            rd_grid->fwrite_EGRID2((dirname / "CASE.UNKNOWN").string().c_str(),
                                   UnitSystem::METRIC);
            REQUIRE(
                !util_fmt_bit8((dirname / "CASE.UNKNOWN").string().c_str()));
        }
    }
}

TEST_CASE("Test utility functions on a regular grid", "[unittest]") {
    GIVEN("A regular grid") {
        int actnum_data[] = {1, 1, 1, 1, 0, 1, 1, 1};
        auto grid = make_rectangular_grid(2, 2, 2, 1.0, 2.0, 3.0, actnum_data);

        SECTION("Grid dimension") {
            REQUIRE(grid->get_nx() == 2);
            REQUIRE(grid->get_ny() == 2);
            REQUIRE(grid->get_nz() == 2);

            size_t nx, ny, nz, nactive;
            grid->get_dims(&nx, &ny, &nz, &nactive);
            REQUIRE(nx == 2);
            REQUIRE(ny == 2);
            REQUIRE(nz == 2);
            REQUIRE(nactive == 7);

            REQUIRE(grid->get_global_size() == 8);
            REQUIRE(grid->get_nactive() == 7);
            REQUIRE(grid->get_active_size() == 7);
        }

        SECTION("name and unit") {
            const char *name = grid->get_name();
            REQUIRE(name == nullptr);

            UnitSystem unit = grid->get_unit_system();
            REQUIRE(unit == UnitSystem::METRIC);

            float scale = grid->output_scaling(UnitSystem::METRIC);
            REQUIRE(scale == 1.0f);
        }

        SECTION("Index") {
            size_t global_idx = grid->get_global_index3(0, 0, 0);
            REQUIRE(global_idx == 0);

            size_t i, j, k;
            grid->get_ijk1(global_idx, &i, &j, &k);
            REQUIRE(i == 0);
            REQUIRE(j == 0);
            REQUIRE(k == 0);

            REQUIRE(grid->ijk_valid(0, 0, 0));
            REQUIRE(grid->ijk_valid(1, 1, 1));
            REQUIRE(!grid->ijk_valid(5, 5, 5));

            auto active_idx = grid->get_active_index3(0, 0, 0);
            REQUIRE(active_idx == 0);

            auto active_idx1 = grid->get_active_index1(global_idx);
            REQUIRE(active_idx1 == 0);

            size_t global_from_active = grid->get_global_index1A(*active_idx);
            REQUIRE(global_from_active == global_idx);
        }

        SECTION("Cell activity") {
            REQUIRE(grid->cell_active3(0, 0, 0));
            REQUIRE(grid->cell_active1(0));
            REQUIRE(!grid->cell_active1(4));

            REQUIRE(grid->cell_valid1(0));
            REQUIRE(!grid->cell_invalid1(0));
        }

        SECTION("Position and geometry") {
            double x, y, z;
            grid->get_xyz3(0, 0, 0, &x, &y, &z);
            REQUIRE(x == 0.5);
            REQUIRE(y == 1.0);
            REQUIRE(z == 1.5);

            grid->get_xyz1(1, &x, &y, &z);
            REQUIRE(x == 1.5);
            REQUIRE(y == 1.0);
            REQUIRE(z == 1.5);

            grid->get_corner_xyz(0, 0, 0, &x, &y, &z);
            REQUIRE(x == 0.0);
            REQUIRE(y == 0.0);
            REQUIRE(z == 0.0);

            grid->get_cell_corner_xyz1(0, 3, &x, &y, &z);
            REQUIRE(x == 1.0);
            REQUIRE(y == 2.0);
            REQUIRE(z == 0.0);

            double corners_x[8], corners_y[8], corners_z[8];
            grid->export_cell_corners1(0, corners_x, corners_y, corners_z);
            REQUIRE(corners_x[0] == 0.0);
            REQUIRE(corners_x[1] == 1.0);
            REQUIRE(corners_x[2] == 0.0);
            REQUIRE(corners_x[3] == 1.0);
            REQUIRE(corners_x[4] == 0.0);
            REQUIRE(corners_x[5] == 1.0);
            REQUIRE(corners_x[6] == 0.0);
            REQUIRE(corners_x[7] == 1.0);

            REQUIRE(corners_y[0] == 0.0);
            REQUIRE(corners_y[1] == 0.0);
            REQUIRE(corners_y[2] == 2.0);
            REQUIRE(corners_y[3] == 2.0);
            REQUIRE(corners_y[4] == 0.0);
            REQUIRE(corners_y[5] == 0.0);
            REQUIRE(corners_y[6] == 2.0);
            REQUIRE(corners_y[7] == 2.0);

            REQUIRE(corners_z[0] == 0.0);
            REQUIRE(corners_z[1] == 0.0);
            REQUIRE(corners_z[2] == 0.0);
            REQUIRE(corners_z[3] == 0.0);
            REQUIRE(corners_z[4] == 3.0);
            REQUIRE(corners_z[5] == 3.0);
            REQUIRE(corners_z[6] == 3.0);
            REQUIRE(corners_z[7] == 3.0);
        }

        SECTION("Cell dimension") {
            double dx = grid->get_cell_dx1(0);
            REQUIRE(dx == 1.0);

            double dy = grid->get_cell_dy1(0);
            REQUIRE(dy == 2.0);

            double dz = grid->get_cell_dz1(0);
            REQUIRE(dz == 3.0);

            double thickness = grid->get_cell_thickness1(0);
            REQUIRE(thickness == 3.0);

            double dx_dist, dy_dist, dz_dist;
            grid->get_distance(0, 1, &dx_dist, &dy_dist, &dz_dist);
            REQUIRE(dx_dist == -1.0);
            REQUIRE(dy_dist == 0.0);
            REQUIRE(dz_dist == 0.0);
        }

        SECTION("Volume and depth") {
            double volume = grid->get_cell_volume1(0);
            REQUIRE(volume == 6.0);

            auto active_idx = grid->get_active_index1(0);
            double volume_a = grid->get_cell_volume1A(*active_idx);
            REQUIRE(volume_a == 6.0);

            double top_a = grid->get_top1A(*active_idx);
            REQUIRE(top_a == 0.0);

            double cdepth = grid->get_cdepth1(0);
            REQUIRE(cdepth == 1.5);

            double top2 = grid->get_top2(0, 0);
            REQUIRE(top2 == 0.0);

            double bottom2 = grid->get_bottom2(0, 0);
            REQUIRE(bottom2 == 6.0);

            auto k_loc = grid->locate_depth(1.5, 0, 0);
            REQUIRE(k_loc == std::variant<OutsideGrid, size_t>{size_t{0}});
            REQUIRE(grid->locate_depth(-1.0, 0, 0) ==
                    std::variant<OutsideGrid, size_t>{OutsideGrid::above});
            REQUIRE(grid->locate_depth(6.0, 0, 0) ==
                    std::variant<OutsideGrid, size_t>{OutsideGrid::below});
        }

        SECTION("Cell containment") {
            double x, y, z;
            grid->get_xyz1(0, &x, &y, &z);

            REQUIRE(grid->cell_contains_xyz1(0, x, y, z));

            auto found_idx = grid->get_global_index_from_xyz(x, y, z, 0);
            REQUIRE(found_idx == 0);

            size_t i_found, j_found;
            bool found_ij = grid->get_ij_from_xy(x, y, 0, &i_found, &j_found);
            REQUIRE(found_ij);
            REQUIRE(i_found == 0);
            REQUIRE(j_found == 0);
        }

        SECTION("Grid properties") {
            REQUIRE(!grid->dual_grid());
            REQUIRE(grid->cell_regular1(0));
            REQUIRE(!grid->use_mapaxes());
        }

        SECTION("LGR functions") {
            REQUIRE(grid->get_num_lgr() == 0);
            REQUIRE(grid->get_lgr_nr() == 0);
            REQUIRE(!grid->has_lgr("test"));
            REQUIRE(!grid->has_lgr_nr(1));
            REQUIRE(grid->get_cell_lgr1(0) == nullptr);
            REQUIRE(grid->test_lgr_consistency());
        }

        SECTION("Coarse cells") {
            REQUIRE(!grid->have_coarse_cells());
            REQUIRE(grid->get_num_coarse_groups() == 0);
            REQUIRE(!grid->cell_in_coarse_group1(0));
        }

        SECTION("Fractures") {
            REQUIRE(grid->get_nactive_fracture() == 0);
            REQUIRE(!grid->get_active_fracture_index1(0));
            REQUIRE(!grid->get_global_index1F(0));
        }

        std::vector<float> expected_zcorn(2 * 2 * 2 * 8);
        for (size_t i = 0; i < 16; i++)
            expected_zcorn[i] = 0.0f;
        for (size_t i = 16; i < 48; i++)
            expected_zcorn[i] = 3.0f;
        for (size_t i = 48; i < 64; i++)
            expected_zcorn[i] = 6.0f;

        std::vector<float> expected_coord{
            0.0, 0.0, 0.0, 0.0, 0.0, 6.0, 1.0, 0.0, 0.0, 1.0, 0.0,
            6.0, 2.0, 0.0, 0.0, 2.0, 0.0, 6.0, 0.0, 2.0, 0.0, 0.0,
            2.0, 6.0, 1.0, 2.0, 0.0, 1.0, 2.0, 6.0, 2.0, 2.0, 0.0,
            2.0, 2.0, 6.0, 0.0, 4.0, 0.0, 0.0, 4.0, 6.0, 1.0, 4.0,
            0.0, 1.0, 4.0, 6.0, 2.0, 4.0, 0.0, 2.0, 4.0, 6.0};

        SECTION("Keyword allocation") {
            auto zcorn_kw = grid->alloc_zcorn_kw();
            REQUIRE(zcorn_kw != nullptr);
            REQUIRE(zcorn_kw->size() == expected_zcorn.size());
            for (size_t i = 0; i < expected_zcorn.size(); i++)
                REQUIRE(zcorn_kw->at<float>(i) == expected_zcorn[i]);

            auto actnum_kw = grid->alloc_actnum_kw();
            REQUIRE(actnum_kw != nullptr);
            REQUIRE(actnum_kw->size() == 8);
            for (size_t i = 0; i < 8; i++)
                REQUIRE(actnum_kw->at<int>(i) == actnum_data[i]);

            auto coord_kw = grid->alloc_coord_kw();
            REQUIRE(coord_kw != nullptr);
            REQUIRE(coord_kw->size() == expected_coord.size());
            for (size_t i = 0; i < coord_kw->size(); i++)
                REQUIRE(coord_kw->at<float>(i) == expected_coord[i]);

            auto volume_kw = grid->alloc_volume_kw(false);
            REQUIRE(volume_kw != nullptr);
            REQUIRE(volume_kw->size() == 8);
            for (size_t i = 0; i < volume_kw->size(); i++)
                REQUIRE(volume_kw->at<double>(i) == 6.0);

            auto volume_kw_active = grid->alloc_volume_kw(true);
            REQUIRE(volume_kw_active != nullptr);
            REQUIRE(volume_kw_active->size() == 7);
            for (size_t i = 0; i < volume_kw_active->size(); i++)
                REQUIRE(volume_kw_active->at<double>(i) == 6.0);
        }

        SECTION("ZCORN and COORD size/data") {
            size_t zcorn_size = grid->get_zcorn_size();
            REQUIRE(zcorn_size == 2 * 2 * 2 * 8);

            size_t coord_size = grid->get_coord_size();
            REQUIRE(coord_size == expected_coord.size());

            std::vector<float> zcorn_data(zcorn_size);
            grid->init_zcorn_data(zcorn_data.data());
            REQUIRE(zcorn_data == expected_zcorn);

            std::vector<float> coord_data(static_cast<size_t>(coord_size));
            grid->init_coord_data(coord_data.data());
            REQUIRE(coord_data == expected_coord);

            std::vector<int> actnum(grid->get_global_size());
            grid->init_actnum_data(actnum.data());
            for (size_t i = 0; i < 8; i++)
                REQUIRE(actnum[i] == actnum_data[i]);
        }

        SECTION("NNC") {
            auto nnc_info_before = grid->get_cell_nnc_info1(0);
            REQUIRE(nnc_info_before == nullptr);

            grid->add_self_nnc(0, 1, 0);

            auto nnc_info = grid->get_cell_nnc_info1(0);
            REQUIRE(nnc_info != nullptr);
            REQUIRE(nnc_info_get_size(nnc_info) == 1);

            auto nnc_vector = nnc_info_get_self_vector(nnc_info);
            REQUIRE(nnc_vector != nullptr);
            REQUIRE(nnc_vector_get_size(nnc_vector) == 1);
            REQUIRE(nnc_vector_iget_grid_index(nnc_vector, 0) == 1);
            REQUIRE(nnc_vector_iget_nnc_index(nnc_vector, 0) == 0);

            REQUIRE(nnc_info_get_lgr_nr(nnc_info) == 0);
            REQUIRE(nnc_vector_get_lgr_nr(nnc_vector) == 0);

            grid->add_self_nnc(0, 2, 1);
            grid->add_self_nnc(0, 3, 2);

            nnc_info = grid->get_cell_nnc_info1(0);
            REQUIRE(nnc_info != nullptr);
            nnc_vector = nnc_info_get_self_vector(nnc_info);
            REQUIRE(nnc_vector_get_size(nnc_vector) == 3);

            REQUIRE(nnc_vector_iget_grid_index(nnc_vector, 0) == 1);
            REQUIRE(nnc_vector_iget_nnc_index(nnc_vector, 0) == 0);
            REQUIRE(nnc_vector_iget_grid_index(nnc_vector, 1) == 2);
            REQUIRE(nnc_vector_iget_nnc_index(nnc_vector, 1) == 1);
            REQUIRE(nnc_vector_iget_grid_index(nnc_vector, 2) == 3);
            REQUIRE(nnc_vector_iget_nnc_index(nnc_vector, 2) == 2);

            const auto &grid_index_list =
                nnc_vector_get_grid_index_list(nnc_vector);
            REQUIRE(grid_index_list.size() == 3);
            REQUIRE(grid_index_list[0] == 1);
            REQUIRE(grid_index_list[1] == 2);
            REQUIRE(grid_index_list[2] == 3);

            const auto &nnc_index_list =
                nnc_vector_get_nnc_index_list(nnc_vector);
            REQUIRE(nnc_index_list.size() == 3);
            REQUIRE(nnc_index_list[0] == 0);
            REQUIRE(nnc_index_list[1] == 1);
            REQUIRE(nnc_index_list[2] == 2);

            grid->add_self_nnc(1, 3, 3);
            grid->add_self_nnc(1, 5, 4);

            auto nnc_info_cell1 = grid->get_cell_nnc_info1(1);
            REQUIRE(nnc_info_cell1 != nullptr);

            auto nnc_vector_cell1 = nnc_info_get_self_vector(nnc_info_cell1);
            REQUIRE(nnc_vector_get_size(nnc_vector_cell1) == 2);
            REQUIRE(nnc_vector_iget_grid_index(nnc_vector_cell1, 0) == 3);
            REQUIRE(nnc_vector_iget_grid_index(nnc_vector_cell1, 1) == 5);

            // cells without NNCs return nullptr
            REQUIRE(grid->get_cell_nnc_info1(4) == nullptr);
            REQUIRE(grid->get_cell_nnc_info1(6) == nullptr);
        }

        SECTION("NNC equality") {
            grid->add_self_nnc(0, 1, 0);
            grid->add_self_nnc(0, 2, 1);

            auto nnc_info_orig = grid->get_cell_nnc_info1(0);
            REQUIRE(nnc_info_orig != nullptr);

            REQUIRE(nnc_info_equal(nnc_info_orig, nnc_info_orig));
            REQUIRE(!nnc_info_equal(nnc_info_orig, nullptr));
            REQUIRE(!nnc_info_equal(nullptr, nnc_info_orig));
        }

        SECTION("NNC with inactive cells") {
            // Add NNC involving the inactive cell 4
            grid->add_self_nnc(3, 4, 0);

            auto nnc_info = grid->get_cell_nnc_info1(3);
            auto nnc_vector = nnc_info_get_self_vector(nnc_info);

            REQUIRE(nnc_vector_get_size(nnc_vector) == 1);
            REQUIRE(nnc_vector_iget_grid_index(nnc_vector, 0) == 4);

            // Verify the inactive cell can also have NNC info
            grid->add_self_nnc(4, 5, 1);
            auto nnc_info_inactive = grid->get_cell_nnc_info1(4);
            REQUIRE(nnc_info_inactive != nullptr);
        }

        GIVEN("A grid keyword") {
            size_t nactive = grid->get_nactive();
            std::vector<float> poro_data(nactive);
            for (size_t i = 0; i < nactive; i++)
                poro_data[i] = 0.2f + static_cast<float>(i) * 0.01f;
            rd::KW kw{"PORO", std::move(poro_data)};

            SECTION("column property") {
                double prop = grid->get_property(&kw, 0, 0, 0);
                REQUIRE(prop >= 0.0);

                auto actual = grid->get_column_property(&kw, 0, 0);
                REQUIRE(actual.size() == 2);
                REQUIRE_THAT(actual[0],
                             Catch::Matchers::WithinAbs(0.2, 0.0001));
                REQUIRE(std::isnan(actual[1]));
            }

            SECTION("Keyword copy") {
                rd::KW target_kw{"TARGET", grid->get_global_size(), RD_FLOAT};
                grid->global_kw_copy(&target_kw, &kw);

                rd::KW compressed_kw{"COMP", grid->get_active_size(), RD_FLOAT};
                grid->compressed_kw_copy(&compressed_kw, &target_kw);
            }
        }
    }
}

TEST_CASE_METHOD(Tmpdir, "rd_grid_load_case", "[unittest]") {
    // rd_grid_load_case accepts a variety of path-like inputs and tries to
    // resolve them to a grid file. To distinguish which file is
    // actually loaded we populate the temporary directory with grids of
    // distinct dimensions and compare the loaded grid to the expected one.
    auto grid_5x5x5 = make_rectangular_grid(5, 5, 5, 1, 1, 1, nullptr);
    auto grid_2x2x2 = make_rectangular_grid(2, 2, 2, 1, 1, 1, nullptr);
    auto grid_3x3x3 = make_rectangular_grid(3, 3, 3, 1, 1, 1, nullptr);

    auto case_basename = dirname / "CASE";
    auto egrid_path = dirname / "CASE.EGRID";
    auto grid_path = dirname / "CASE.GRID";
    auto only_grid_base = dirname / "ONLYGRID";
    auto only_grid_path = dirname / "ONLYGRID.GRID";
    auto fegrid_base = dirname / "ONLYFEGRID";
    auto fegrid_path = dirname / "ONLYFEGRID.FEGRID";

    grid_5x5x5->fwrite_EGRID2(egrid_path.string().c_str(), UnitSystem::METRIC);
    grid_2x2x2->fwrite_GRID2(grid_path.string().c_str(), UnitSystem::METRIC);
    grid_3x3x3->fwrite_GRID2(only_grid_path.string().c_str(),
                             UnitSystem::METRIC);
    write_fegrid_minimal(fegrid_path);
    auto read_fegrid = read_grid(fegrid_path);

    auto load_and_compare = [](const fs::path &case_path,
                               rd_grid_type *expected) {
        auto loaded = rd_grid_ptr(rd_grid_load_case(case_path.string().c_str()),
                                  &rd_grid_free);
        REQUIRE(loaded != nullptr);
        REQUIRE(loaded->compare(expected, true, true, true));
    };

    GIVEN("A path pointing directly to an existing .EGRID file") {
        THEN("the grid contained in that file is loaded") {
            load_and_compare(egrid_path, grid_5x5x5.get());
        }
    }

    GIVEN("A path pointing directly to an existing .GRID file") {
        THEN("the grid contained in that file is loaded") {
            load_and_compare(grid_path, grid_2x2x2.get());
        }
    }

    GIVEN("A basename with both an .EGRID and a .GRID on disc") {
        THEN("the .EGRID is preferred over the .GRID") {
            load_and_compare(case_basename, grid_5x5x5.get());
        }
    }

    GIVEN("A path to a non-grid file sharing the basename with grid files") {
        auto data_path = dirname / "CASE.DATA";
        {
            std::ofstream ofs(data_path);
            ofs << "RUNSPEC\n";
        }
        THEN("the basename is extracted and the matching grid is loaded") {
            load_and_compare(data_path, grid_5x5x5.get());
        }
    }

    GIVEN("A path to an unformatted non-grid file sharing the basename with "
          "grid files") {
        auto unrst_path = dirname / "CASE.UNRST";
        {
            std::ofstream ofs(unrst_path);
            ofs << "restart stub";
        }
        THEN("the matching unformatted grid is loaded") {
            load_and_compare(unrst_path, grid_5x5x5.get());
        }
    }

    GIVEN("A path that does not correspond to any grid on disc") {
        auto missing_path = dirname / "NOPE";
        THEN("no grid is returned") {
            REQUIRE(rd_grid_load_case(missing_path.string().c_str()) ==
                    nullptr);
        }

        AND_GIVEN("a path with a grid-like extension that does not exist") {
            auto missing_egrid = dirname / "DOES_NOT_EXIST.EGRID";
            THEN("no grid is returned") {
                REQUIRE(rd_grid_load_case(missing_egrid.string().c_str()) ==
                        nullptr);
            }
        }
    }

    GIVEN("A basename for which only a .GRID file exists") {
        THEN("the .GRID file is loaded") {
            load_and_compare(only_grid_base, grid_3x3x3.get());
        }

        AND_GIVEN("an unformatted non-grid file alongside the .GRID") {
            auto unrst_path = dirname / "ONLYGRID.UNRST";
            {
                std::ofstream ofs(unrst_path);
                ofs << "restart stub";
            }
            THEN("the .GRID file is still loaded") {
                load_and_compare(unrst_path, grid_3x3x3.get());
            }
        }
    }

    GIVEN("A basename for which only a formatted .FEGRID file exists") {
        THEN("the .FEGRID file is loaded") {
            load_and_compare(fegrid_base, read_fegrid.get());
        }
    }

    GIVEN("A direct path to an existing .FEGRID file") {
        THEN("the formatted EGRID at that path is loaded") {
            load_and_compare(fegrid_path, read_fegrid.get());
        }
    }

    GIVEN("A path with a lowercase grid extension") {
        // Extensions are accepted case-insensitively by rd_get_file_type.
        auto lower_egrid_path = dirname / "LOWER.egrid";
        grid_2x2x2->fwrite_EGRID2(lower_egrid_path.string().c_str(),
                                  UnitSystem::METRIC);
        THEN("the file is recognized and loaded") {
            load_and_compare(lower_egrid_path, grid_2x2x2.get());
        }
    }

    GIVEN("A direct path to a non-existing .EGRID file") {
        auto missing_egrid = dirname / "MISSING.EGRID";
        THEN("no grid is returned") {
            REQUIRE(rd_grid_load_case(missing_egrid.string().c_str()) ==
                    nullptr);
        }
    }

    GIVEN("A direct path to a non-existing .FEGRID file") {
        auto missing_fegrid = dirname / "MISSING.FEGRID";
        THEN("no grid is returned") {
            REQUIRE(rd_grid_load_case(missing_fegrid.string().c_str()) ==
                    nullptr);
        }
    }

    GIVEN("A formatted non-grid file (FUNRST) sharing the basename with an "
          "unformatted .EGRID only") {
        // Case 2: the input file has formatted/unformatted status. When the
        // sentinel is formatted (FUNRST -> fmt_file=true), the function looks
        // only for FEGRID/FGRID and must NOT pick up the unformatted EGRID
        // that exists for the same basename.
        auto funrst_path = dirname / "CASE.FUNRST";
        {
            std::ofstream ofs(funrst_path);
            ofs << "formatted restart stub";
        }
        THEN("no grid is returned even though an unformatted .EGRID exists") {
            REQUIRE(rd_grid_load_case(funrst_path.string().c_str()) == nullptr);
        }
    }

    GIVEN("A formatted non-grid file alongside a .FEGRID with the same "
          "basename") {
        auto funrst_path = dirname / "ONLYFEGRID.FUNRST";
        {
            std::ofstream ofs(funrst_path);
            ofs << "formatted restart stub";
        }
        THEN("the formatted .FEGRID is loaded") {
            load_and_compare(funrst_path, read_fegrid.get());
        }
    }

    GIVEN("A basename with both .FEGRID and a .FGRID") {
        auto basename = dirname / "BOTHF";
        auto fegrid = dirname / "BOTHF.FEGRID";
        auto fgrid = dirname / "BOTHF.FGRID";
        write_fegrid_minimal(fegrid);
        {
            std::ofstream ofs(fgrid);
            ofs << "stub";
        }
        auto expected = read_grid(fegrid);
        THEN("the .FEGRID is preferred over the .FGRID") {
            load_and_compare(basename, expected.get());
        }
    }

    GIVEN("A basename with .GRID and .FEGRID") {
        auto basename = dirname / "MIX";
        auto mix_grid = dirname / "MIX.GRID";
        auto mix_fegrid = dirname / "MIX.FEGRID";
        grid_2x2x2->fwrite_GRID2(mix_grid.string().c_str(), UnitSystem::METRIC);
        write_fegrid_minimal(mix_fegrid);
        THEN("the .GRID is preferred over the .FEGRID") {
            load_and_compare(basename, grid_2x2x2.get());
        }
    }

    GIVEN("A direct path to a file with a double extension") {
        auto double_ext_path = dirname / "CASE.HIST.EGRID";
        grid_2x2x2->fwrite_EGRID2(double_ext_path.string().c_str(),
                                  UnitSystem::METRIC);
        THEN("the file is recognized by its final extension and loaded") {
            load_and_compare(double_ext_path, grid_2x2x2.get());
        }
        THEN("When the basename is given, the first extension is removed") {
            auto basename_with_dot = dirname / "CASE.HIST";
            auto no_ext_egrid = dirname / "CASE.EGRID";
            grid_5x5x5->fwrite_EGRID2(no_ext_egrid.string().c_str(),
                                      UnitSystem::METRIC);
            // Load and compare with "CASE.HIST" considers "CASE" the casename
            // and finds the file "CASE.EGRID".
            load_and_compare(basename_with_dot, grid_5x5x5.get());
        }
    }

    GIVEN("A grid located in a subdirectory") {
        auto subdir = dirname / "subdir";
        fs::create_directory(subdir);
        auto sub_egrid = subdir / "SUB.EGRID";
        grid_2x2x2->fwrite_EGRID2(sub_egrid.string().c_str(),
                                  UnitSystem::METRIC);

        THEN("a direct path to the file loads the grid") {
            load_and_compare(sub_egrid, grid_2x2x2.get());
        }
        THEN("a basename including the subdirectory loads the grid") {
            load_and_compare(subdir / "SUB", grid_2x2x2.get());
        }
    }

    GIVEN("A grid located in a subdirectory whose name contains a dot") {
        auto subdir = dirname / "sub.with.dot";
        fs::create_directory(subdir);
        auto sub_egrid = subdir / "INSIDE.EGRID";
        grid_3x3x3->fwrite_EGRID2(sub_egrid.string().c_str(),
                                  UnitSystem::METRIC);

        THEN("a direct path to the file loads the grid") {
            load_and_compare(sub_egrid, grid_3x3x3.get());
        }
        THEN("a basename including the dotted subdirectory loads the grid") {
            load_and_compare(subdir / "INSIDE", grid_3x3x3.get());
        }
    }
}
