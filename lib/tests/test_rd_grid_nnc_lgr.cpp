#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cstddef>
#include <ios>
#include <memory>
#include <optional>
#include <stdexcept>
#include <filesystem>
#include <string>
#include <vector>

#include <resdata/rd_grid.hpp>
#include <resdata/rd_kw.hpp>
#include <resdata/rd_kw_magic.hpp>
#include <resdata/nnc_info.hpp>
#include <resdata/nnc_vector.hpp>
#include <resdata/FortIO.hpp>
#include <resdata/rd_endian_flip.hpp>

#include "grid_fixtures.hpp"
#include "resdata/rd_util.hpp"
#include "tmpdir.hpp"

using namespace Catch;
using namespace Matchers;

TEST_CASE_METHOD(Tmpdir, "Load EGRID with a single LGR", "[unittest]") {
    GIVEN("An EGRID file containing a main grid and one LGR") {
        auto filename = dirname / "LGR.EGRID";
        auto grid = load_egrid_with_single_lgr(filename, 3, 3, 3, 2, 2, 2, 1, 1,
                                               1, "LGR1");

        THEN("The grid has the LGR") {
            REQUIRE(grid != nullptr);
            REQUIRE(grid->get_num_lgr() == 1);
            REQUIRE(grid->has_lgr("LGR1"));

            rd::Grid *lgr = grid->get_lgr("LGR1");
            REQUIRE(lgr != nullptr);
            REQUIRE(lgr->get_nx() == 2);
            REQUIRE(lgr->get_ny() == 2);
            REQUIRE(lgr->get_nz() == 2);
            REQUIRE(lgr->get_lgr_nr() == 1);

            AND_THEN("rd_grid_iget_lgr returns the same LGR grid as the "
                     "name-based lookup") {
                REQUIRE(grid->iget_lgr(0) == lgr);
            }

            AND_THEN("The LGR tree is reported as consistent") {
                REQUIRE(grid->test_lgr_consistency());
            }

            AND_THEN("The main grid is single-porosity, so fracture queries "
                     "returns -1") {
                REQUIRE(!grid->get_active_fracture_index1(0));
                REQUIRE(!grid->get_global_index1F(0));
            }

            AND_THEN("rd_grid_init_actnum_data writes one entry per main-grid "
                     "cell matching the per-cell active status") {
                const size_t size = grid->get_global_size();
                std::vector<int> actnum(size);
                grid->init_actnum_data(actnum.data());
                for (size_t i = 0; i < size; i++)
                    REQUIRE(actnum[i] == (grid->cell_active1(i) ? 1 : 0));
            }

            AND_THEN("Read/write preserves the lgr") {
                auto grid_filename = dirname / "LGR.GRID";
                grid->fwrite_GRID2(grid_filename.string().c_str(),
                                   UnitSystem::METRIC);
                REQUIRE(fs::exists(grid_filename));

                auto reloaded = rd::Grid::read(grid_filename);
                REQUIRE(reloaded != nullptr);
                REQUIRE(reloaded->get_num_lgr() == 1);
                REQUIRE(reloaded->has_lgr("LGR1"));
            }
        }
    }
}

TEST_CASE_METHOD(
    Tmpdir,
    "test_that_cells_past_the_end_of_sparse_storage_have_no_lgr_or_"
    "nnc_and_out_of_range_cells_throw",
    "[unittest]") {
    auto grid = load_egrid_with_single_lgr(dirname / "SPARSE.EGRID", 3, 3, 3, 2,
                                           2, 2, 1, 1, 1, "LGR1");
    const size_t host_index = 13;
    const size_t last_index = grid->get_global_size() - 1;

    REQUIRE(grid->get_cell_lgr1(host_index) == grid->get_lgr("LGR1"));
    REQUIRE(grid->get_cell_lgr1(0) == nullptr);
    REQUIRE(grid->get_cell_lgr1(last_index) == nullptr);
    REQUIRE(grid->get_cell_nnc_info1(last_index) == nullptr);

    REQUIRE_THROWS_AS(grid->get_cell_lgr1(last_index + 1), std::out_of_range);
    REQUIRE_THROWS_AS(grid->get_cell_nnc_info1(last_index + 1),
                      std::out_of_range);
    REQUIRE_THROWS_AS(grid->add_self_nnc(last_index + 1, 0, 0),
                      std::out_of_range);
}

TEST_CASE_METHOD(Tmpdir,
                 "test_that_egrid_write_of_an_lgr_preserves_the_host_cells",
                 "[unittest]") {
    auto grid = load_egrid_with_single_lgr(dirname / "HOST.EGRID", 3, 3, 3, 2,
                                           2, 2, 1, 1, 1, "LGR1");
    auto filename = dirname / "HOST_WRITTEN.EGRID";
    grid->fwrite_EGRID(filename.string().c_str(), UnitSystem::METRIC);

    auto reloaded = rd::Grid::read(filename);
    const rd::Grid *lgr = reloaded->get_lgr("LGR1");
    REQUIRE(reloaded->get_cell_lgr1(13) == lgr);
    for (size_t i = 0; i < lgr->get_global_size(); i++)
        REQUIRE(lgr->get_host_cell(i) == std::optional<size_t>{13});
    REQUIRE(reloaded->test_lgr_consistency());
}

TEST_CASE_METHOD(Tmpdir,
                 "Load EGRID with NNCs between the main grid and an LGR",
                 "[unittest]") {
    // The NNCHEAD section for the LGR references global-grid cells via NNCG
    // and LGR cells via NNCL.
    const std::vector<int> nncg = {1};
    const std::vector<int> nncl = {1};

    GIVEN("A grid with a single LGR and an NNCG/NNCL pair") {
        auto filename = dirname / "LGR_NNC.EGRID";
        auto grid = load_egrid_with_single_lgr(filename, 3, 3, 3, 2, 2, 2, 1, 1,
                                               1, "LGR1", nullptr, nncg, nncl);

        THEN("The grid has the lgr") {
            REQUIRE(grid != nullptr);
            REQUIRE(grid->has_lgr("LGR1"));
        }
    }
}

TEST_CASE_METHOD(Tmpdir, "A negative lgr_nr in the file is rejected",
                 "[unittest]") {
    // lgr_nr is a signed 32 bit field in the file format, but is used as an
    // index into the lgr map, so a negative value must be rejected on read.
    const std::vector<int> nncg = {1};
    const std::vector<int> nncl = {1};

    GIVEN("An EGRID where the NNCHEAD lgr_nr is negative") {
        auto filename = dirname / "NEGATIVE_NNC_LGR.EGRID";
        write_egrid_with_single_lgr(filename, 3, 3, 3, 2, 2, 2, 1, 1, 1, "LGR1",
                                    nullptr, nncg, nncl, std::nullopt,
                                    /*lgr_grid_nr=*/1, /*nnc_lgr_nr=*/-1);

        THEN("Loading the grid throws") {
            REQUIRE_THROWS_AS(rd::Grid::read(filename), std::invalid_argument);
        }
    }

    GIVEN("An EGRID where the LGR GRIDHEAD lgr_nr is negative") {
        auto filename = dirname / "NEGATIVE_GRIDHEAD_LGR.EGRID";
        write_egrid_with_single_lgr(filename, 3, 3, 3, 2, 2, 2, 1, 1, 1, "LGR1",
                                    nullptr, {}, {}, std::nullopt,
                                    /*lgr_grid_nr=*/-1);

        THEN("Loading the grid throws") {
            REQUIRE_THROWS_AS(rd::Grid::read(filename), std::invalid_argument);
        }
    }
}

TEST_CASE_METHOD(Tmpdir, "Load EGRID with nested LGRs", "[unittest]") {
    GIVEN("An EGRID file with an outer LGR and an inner LGR nested in it") {
        auto filename = dirname / "NESTED.EGRID";
        auto grid =
            load_egrid_with_nested_lgr(filename, 3, 3, 3, 1, 1, 1, 2, 2, 2,
                                       "OUTER", 0, 0, 0, 2, 2, 2, "INNER");

        THEN("The grid can be loaded and has both LGRs") {
            REQUIRE(grid != nullptr);
            REQUIRE(grid->get_num_lgr() == 2);
            REQUIRE(grid->has_lgr("OUTER"));
            REQUIRE(grid->has_lgr("INNER"));
        }
    }
}

TEST_CASE_METHOD(Tmpdir, "Load GRID file with two-element LGR_KW",
                 "[unittest]") {
    GIVEN("A GRID file whose LGR_KW has an empty parent name") {
        auto filename = dirname / "LGR_EMPTY.GRID";
        auto grid = load_grid_file_with_lgr_parent(filename, "LGR1", "");

        THEN("The file loads and has the LGR") {
            REQUIRE(grid != nullptr);
            REQUIRE(grid->get_num_lgr() == 1);
            REQUIRE(grid->has_lgr("LGR1"));
        }
    }

    GIVEN("A GRID file whose LGR_KW declares parent = \"GLOBAL\"") {
        auto filename = dirname / "LGR_GLOBAL.GRID";
        auto grid =
            load_grid_file_with_lgr_parent(filename, "LGR1", GLOBAL_STRING);

        THEN("The file loads and the main grid has the LGR") {
            REQUIRE(grid != nullptr);
            REQUIRE(grid->get_num_lgr() == 1);
            REQUIRE(grid->has_lgr("LGR1"));
        }
    }

    GIVEN("A GRID file with a nested LGR whose parent is another LGR") {
        auto filename = dirname / "LGR_NESTED.GRID";
        auto grid = load_grid_file_with_nested_lgr(filename, "OUTER", "INNER");

        THEN("The file loads and the nested LGR is hosted by the outer LGR") {
            REQUIRE(grid != nullptr);
            REQUIRE(grid->get_num_lgr() == 2);
            REQUIRE(grid->has_lgr("OUTER"));
            REQUIRE(grid->has_lgr("INNER"));
        }
    }
}

TEST_CASE_METHOD(Tmpdir, "LGR name lookup functions", "[unittest]") {
    GIVEN("An EGRID file with two nested LGRs") {
        auto filename = dirname / "LGR_NAMES.EGRID";
        auto grid =
            load_egrid_with_nested_lgr(filename, 3, 3, 3, 1, 1, 1, 2, 2, 2,
                                       "OUTER", 0, 0, 0, 2, 2, 2, "INNER");
        REQUIRE(grid != nullptr);
        REQUIRE(grid->get_num_lgr() == 2);

        THEN("rd_grid_iget_lgr_name returns the LGR names by index and NULL "
             "for out-of-range indices") {
            std::string first = grid->iget_lgr_name(0);
            std::string second = grid->iget_lgr_name(1);
            REQUIRE((first == "OUTER" || first == "INNER"));
            REQUIRE((second == "OUTER" || second == "INNER"));
            REQUIRE(first != second);
            REQUIRE(grid->iget_lgr_name(2) == nullptr);
        }

        THEN("rd_grid_get_lgr_name returns the main grid name for lgr_nr=0 "
             "and the LGR name for a valid lgr_nr") {
            std::string main_name = grid->get_lgr_name(0);
            REQUIRE(main_name == filename.string());

            size_t outer_nr = grid->get_lgr("OUTER")->get_lgr_nr();
            size_t inner_nr = grid->get_lgr("INNER")->get_lgr_nr();
            REQUIRE(outer_nr != 0);
            REQUIRE(inner_nr != 0);
            REQUIRE(outer_nr != inner_nr);

            std::string outer_name = grid->get_lgr_name(outer_nr);
            std::string inner_name = grid->get_lgr_name(inner_nr);
            REQUIRE(outer_name == "OUTER");
            REQUIRE(inner_name == "INNER");
        }

        THEN("rd_grid_has_lgr_nr returns true for each LGR's lgr_nr and "
             "false for an lgr_nr past the end of the map") {
            size_t outer_nr = grid->get_lgr("OUTER")->get_lgr_nr();
            size_t inner_nr = grid->get_lgr("INNER")->get_lgr_nr();
            REQUIRE(grid->has_lgr_nr(outer_nr));
            REQUIRE(grid->has_lgr_nr(inner_nr));
            size_t past_end = std::max(outer_nr, inner_nr) + 1;
            REQUIRE(!grid->has_lgr_nr(past_end));
        }

        THEN("rd_grid_iget_lgr returns the same LGR pointer as the hash "
             "lookup rd_grid_get_lgr, at every valid index") {
            const size_t num_lgr = grid->get_num_lgr();
            for (size_t i = 0; i < num_lgr; ++i) {
                const char *lgr_name = grid->iget_lgr_name(i);
                REQUIRE(lgr_name != nullptr);
                rd::Grid *by_index = grid->iget_lgr(i);
                rd::Grid *by_name = grid->get_lgr(lgr_name);
                REQUIRE(by_index != nullptr);
                REQUIRE(by_index == by_name);
            }
        }

        THEN("rd_grid_get_lgr_from_lgr_nr resolves each LGR's lgr_nr back to "
             "the same pointer as rd_grid_get_lgr") {
            size_t outer_nr = grid->get_lgr("OUTER")->get_lgr_nr();
            size_t inner_nr = grid->get_lgr("INNER")->get_lgr_nr();
            REQUIRE(grid->get_lgr_from_lgr_nr(outer_nr) ==
                    grid->get_lgr("OUTER"));
            REQUIRE(grid->get_lgr_from_lgr_nr(inner_nr) ==
                    grid->get_lgr("INNER"));
        }
    }
}

TEST_CASE_METHOD(Tmpdir, "Load EGRID with MAPAXES", "[unittest]") {
    GIVEN("A grid with rotated MAPAXES") {
        // MAPAXES = (y_axis_end, origin, x_axis_end) pairs of (x,y).
        // Here the origin is offset to (10, 20) and the axes are rotated
        // by 45 degrees.
        const float mapaxes[6] = {
            10.0f, 21.0f, // y-axis end point
            10.0f, 20.0f, // origin
            11.0f, 21.0f, // x-axis end point
        };
        auto filename = dirname / "MAPAXES.EGRID";
        auto grid = load_egrid_with_single_lgr(filename, 3, 3, 3, 2, 2, 2, 1, 1,
                                               1, "LGR1", mapaxes);

        REQUIRE(grid != nullptr);

        THEN("The grid reports that mapaxes are in use") {
            REQUIRE(grid->use_mapaxes());
        }

        THEN("The regenerated COORD keyword contains inv-transformed "
             "(local-frame) pillar coordinates") {
            auto coord_kw = grid->alloc_coord_kw();
            REQUIRE(coord_kw != nullptr);
            const size_t nx = grid->get_nx();
            const size_t ny = grid->get_ny();
            REQUIRE(coord_kw->size() == RD_GRID_COORD_SIZE(nx, ny));
            const auto &data = coord_kw->get_vector<float>();
            // Fixture main grid: 3x3x3 unit cells, so pillar (i,j) has
            // local top (i,j,0) and bottom (i,j,3). MAPAXES would offset
            // x by at least the origin (10), so observing x==i, y==j
            // proves the values are in the local (inv-transformed) frame.
            for (size_t j = 0; j <= ny; j++) {
                for (size_t i = 0; i <= nx; i++) {
                    size_t offset = 6 * (j * (nx + 1) + i);
                    REQUIRE(data[offset + 0] == static_cast<float>(i));
                    REQUIRE(data[offset + 1] == static_cast<float>(j));
                    REQUIRE(data[offset + 2] == 0.0f);
                    REQUIRE(data[offset + 3] == static_cast<float>(i));
                    REQUIRE(data[offset + 4] == static_cast<float>(j));
                    REQUIRE(data[offset + 5] == 3.0f);
                }
            }
        }

        THEN("Writing the grid transforms the coords back") {
            auto grid_filename = dirname / "MAPAXES.GRID";
            grid->fwrite_GRID2(grid_filename.string().c_str(),
                               UnitSystem::METRIC);
            REQUIRE(fs::exists(grid_filename));

            ERT::FortIO fortio(grid_filename.string(), std::ios_base::in);

            std::unique_ptr<rd::KW> first_corners{nullptr};
            while (true) {
                auto kw = rd::KW::fread(fortio);
                if (kw == nullptr)
                    break;
                if (kw->name() == CORNERS_KW) {
                    first_corners = std::move(kw);
                    break;
                }
            }

            REQUIRE(first_corners != nullptr);
            REQUIRE(first_corners->size() == 24);
            const auto &corners = first_corners->get_vector<float>();
            // Main grid cell (0,0,0) is a unit cell; in the local frame
            // its corners are at the 8 combinations of {0,1} in each axis.
            const float expected[24] = {
                0.0f, 0.0f, 0.0f, // corner 0
                1.0f, 0.0f, 0.0f, // corner 1
                0.0f, 1.0f, 0.0f, // corner 2
                1.0f, 1.0f, 0.0f, // corner 3
                0.0f, 0.0f, 1.0f, // corner 4
                1.0f, 0.0f, 1.0f, // corner 5
                0.0f, 1.0f, 1.0f, // corner 6
                1.0f, 1.0f, 1.0f, // corner 7
            };
            for (size_t i = 0; i < 24; i++)
                REQUIRE_THAT(corners[i], WithinAbs(expected[i], 0.1f));
        }

        THEN("alloc_mapaxes_kw returns kw with mapaxes") {
            auto kw = grid->alloc_mapaxes_kw();
            REQUIRE(kw);
            REQUIRE((*kw)->size() == 6);
            const auto &data = (*kw)->get_vector<float>();
            for (size_t i = 0; i < 6; i++)
                REQUIRE(data[i] == mapaxes[i]);
        }
    }

    GIVEN("An EGRID file with a degenerate MAPAXES whose axes are collinear") {
        const float mapaxes[6] = {
            2.0f, 0.0f, // y-axis end point (collinear with x-axis)
            0.0f, 0.0f, // origin
            1.0f, 0.0f, // x-axis end point
        };
        auto filename = dirname / "MAPAXES_DEGENERATE.EGRID";
        auto grid = load_egrid_with_single_lgr(filename, 2, 2, 2, 2, 2, 2, 0, 0,
                                               0, "LGR1", mapaxes);

        THEN("The grid loads and reports that mapaxes are not in use") {
            REQUIRE(grid != nullptr);
            REQUIRE_FALSE(grid->use_mapaxes());
        }
    }
}

TEST_CASE_METHOD(Tmpdir, "Load GRID file with MAPAXES", "[unittest]") {
    GIVEN("A .GRID file with a MAPAXES keyword in the main grid section") {
        const float mapaxes[6] = {
            10.0f, 21.0f, // y-axis end point
            10.0f, 20.0f, // origin
            11.0f, 21.0f, // x-axis end point
        };
        auto filename = dirname / "MAPAXES.GRID";
        auto grid = load_grid_file_with_mapaxes(filename, mapaxes);

        THEN("The grid loads and reports that mapaxes are in use") {
            REQUIRE(grid != nullptr);
            REQUIRE(grid->use_mapaxes());
        }
    }
}

TEST_CASE_METHOD(Tmpdir, "Load GRID file with an even-nz main grid and an LGR",
                 "[unittest]") {
    // When the main grid's nz is even, the dual-porosity heuristic is
    // entered. If an LGR is present, num_corners exceeds nx*ny*nz and the
    // fracture_index is set to nx*ny*nz/2
    GIVEN("A .GRID file with a 1x1x2 main grid and a 1x1x1 LGR") {
        auto filename = dirname / "EVEN_NZ_WITH_LGR.GRID";
        auto grid = load_grid_file_main_with_lgr(filename, 1, 1, 2);

        THEN("The file loads successfully and is not dual-porosity") {
            REQUIRE(grid != nullptr);
            REQUIRE_FALSE(grid->dual_grid());
            REQUIRE(grid->has_lgr("LGR1"));
        }
    }
}

TEST_CASE_METHOD(Tmpdir, "Dual-porosity EGRID with NNC is loaded",
                 "[unittest]") {
    const int nx = 1, ny = 1, nz = 4; // 2 matrix + 2 fracture layers
    const int size = nx * ny * nz;
    std::vector<int> actnum(size, CELL_ACTIVE_MATRIX | CELL_ACTIVE_FRACTURE);

    // First NNC connects two matrix cells (valid); the second references a
    // fracture cell index > grid->size (= nx*ny*nz/2 = 2) which is discarded
    const std::vector<int> nnc1 = {1, 3};
    const std::vector<int> nnc2 = {2, 4};

    GIVEN("A dual-porosity EGRID with NNCs referencing fracture cells") {
        auto filename = dirname / "DUALP_NNC.EGRID";
        auto grid = load_egrid_dual_porosity(filename, nx, ny, nz,
                                             actnum.data(), nnc1, nnc2);
        REQUIRE(grid != nullptr);

        THEN("The first NNC is matrix and the second is fracture") {

            // cell 0 has an NNC
            rd::NNCInfo *info0 = grid->get_cell_nnc_info1(0);
            REQUIRE(info0 != nullptr);
            const rd::NNCVector *self0 = info0->get_self_vector();
            REQUIRE(self0 != nullptr);
            REQUIRE(self0->iget_grid_index(0) == 1);

            // Cell 1 has no NNC
            rd::NNCInfo *info1 = grid->get_cell_nnc_info1(1);
            REQUIRE(info1 == nullptr);
        }
    }
}

TEST_CASE_METHOD(Tmpdir, "Fracture-index queries on a dual-porosity grid",
                 "[unittest]") {
    // Dual porosity gives each cell a matrix-copy and a fracture-copy, so
    // the grid maintains a second active-index for fracture-active
    // cells in addition to the matrix-active one.
    const int nx = 2, ny = 2, nz = 2;
    const size_t size = nx * ny * nz;

    // Mark every cell as both matrix- and fracture-active, except cell 0
    // which is only matrix-active.
    std::vector<int> actnum(size, CELL_ACTIVE_MATRIX | CELL_ACTIVE_FRACTURE);
    actnum[0] = CELL_ACTIVE_MATRIX;

    auto filename = dirname / "DUALP_FRAC.EGRID";
    auto grid = load_egrid_dual_porosity(filename, nx, ny, nz, actnum.data());

    const size_t nactive_fracture = grid->get_nactive_fracture();

    THEN("The count of fracture-active cells matches the ACTNUM encoding") {
        REQUIRE(nactive_fracture == size - 1);
    }

    THEN("Each fracture-active cell maps to a fracture index") {
        std::vector<bool> seen(nactive_fracture, false);
        for (size_t g = 0; g < size; ++g) {
            auto f = grid->get_active_fracture_index1(g);
            if (actnum[g] & CELL_ACTIVE_FRACTURE) {
                REQUIRE(f.has_value());
                REQUIRE(*f < nactive_fracture);
                REQUIRE_FALSE(seen[*f]);
                seen[*f] = true;
                REQUIRE(grid->get_global_index1F(*f) == g);
            } else {
                REQUIRE(!f);
            }
        }
        for (bool s : seen)
            REQUIRE(s);
    }

    THEN("A fracture index past the last active returns -1") {
        REQUIRE(!grid->get_global_index1F(nactive_fracture));
    }
}

TEST_CASE_METHOD(Tmpdir, "Load EGRID with amalgamated NNCs between two LGRs",
                 "[unittest]") {
    // NNCHEADA + NNA1 + NNA2 describe NNCs between two different LGRs and
    // drive the amalgamated path rd_grid_init_nnc_amalgamated.
    const std::vector<int> nna1 = {1};
    const std::vector<int> nna2 = {1};

    GIVEN("An EGRID file with two LGRs and an amalgamated NNC section") {
        auto filename = dirname / "LGR_AMALGAMATED_NNC.EGRID";
        auto grid = load_egrid_with_two_lgrs_and_amalgamated_nnc(
            filename, 3, 3, 3, "LGR1", 0, 0, 0, "LGR2", 2, 2, 2, nna1, nna2);

        THEN("The file loads and both LGRs are present") {
            REQUIRE(grid != nullptr);
            REQUIRE(grid->has_lgr("LGR1"));
            REQUIRE(grid->has_lgr("LGR2"));
        }
    }
}

bool is_hosted_by(const rd::Grid *parent, const rd::Grid *child) {
    const size_t n = parent->get_global_size();
    for (size_t i = 0; i < n; ++i)
        if (parent->get_cell_lgr1(i) == child)
            return true;
    return false;
}

TEST_CASE_METHOD(Tmpdir, "Fetching lgr by name and index") {
    GIVEN("An EGRID with a single LGR named 'MYLGR'") {
        auto filename = dirname / "EGRID_NAME_BASIC.EGRID";
        auto grid = load_egrid_with_single_lgr(filename, 2, 2, 2, 1, 1, 1, 0, 0,
                                               0, "MYLGR");
        REQUIRE(grid != nullptr);

        THEN("LGR can be fetched by name and index") {
            REQUIRE(grid->get_num_lgr() == 1);
            REQUIRE(grid->has_lgr("MYLGR"));
            REQUIRE(std::string(grid->iget_lgr_name(0)) == "MYLGR");
        }

        WHEN("Calling rd_grid_iget_lgr") {
            rd::Grid *expected = grid->iget_lgr(0);
            REQUIRE(expected != nullptr);

            THEN("It returns the same as get_lgr with its name") {
                REQUIRE(grid->get_lgr("MYLGR") == expected);
            }

            THEN("It returns the same as get_lgr with its name with "
                 "surrounding whitespace") {
                REQUIRE(grid->get_lgr("  MYLGR") == expected);
                REQUIRE(grid->get_lgr("MYLGR   ") == expected);
                REQUIRE(grid->get_lgr("  MYLGR  ") == expected);
                REQUIRE_THROWS(grid->get_lgr("\tMYLGR"));
            }
        }
        SECTION("throws for an unknown name") {
            REQUIRE_THROWS(grid->get_lgr("NOPE"));
        }
    }

    GIVEN("An EGRID whose LGR_KW will be space padded") {
        auto filename = dirname / "EGRID_NAME_PAD.EGRID";
        auto grid = load_egrid_with_single_lgr(filename, 2, 2, 2, 1, 1, 1, 0, 0,
                                               0, "AB");
        REQUIRE(grid != nullptr);

        THEN("The name has no trailing whitespace") {
            std::string name = grid->iget_lgr_name(0);
            REQUIRE(name == "AB");
            REQUIRE(grid->has_lgr("AB"));
        }
    }

    GIVEN("An EGRID with an empty LGR_PARENTW") {
        auto filename = dirname / "EGRID_PARENT_EMPTY.EGRID";
        auto grid = load_egrid_with_single_lgr(filename, 2, 2, 2, 1, 1, 1, 0, 0,
                                               0, "LGR1");
        REQUIRE(grid != nullptr);

        const rd::Grid *lgr = grid->get_lgr("LGR1");
        REQUIRE(lgr != nullptr);

        THEN("The LGR is hosted by the main grid") {
            REQUIRE(is_hosted_by(grid.get(), lgr));
        }
    }

    GIVEN("An EGRID without any LGR_PARENT at all") {
        auto filename = dirname / "EGRID_PARENT_MISSING.EGRID";
        write_egrid_with_single_lgr_no_parent_kw(filename, "LGR1");
        auto grid = rd::Grid::read(filename);
        REQUIRE(grid != nullptr);
        REQUIRE(grid->has_lgr("LGR1"));

        const rd::Grid *lgr = grid->get_lgr("LGR1");

        THEN("The LGR is hosted by the main grid") {
            REQUIRE(is_hosted_by(grid.get(), lgr));
        }
    }

    GIVEN("An EGRID with a nested LGR whose LGR_PARENT names another LGR") {
        auto filename = dirname / "EGRID_PARENT_NESTED.EGRID";
        auto grid =
            load_egrid_with_nested_lgr(filename, 3, 3, 3, 1, 1, 1, 2, 2, 2,
                                       "OUTER", 0, 0, 0, 2, 2, 2, "INNER");
        REQUIRE(grid != nullptr);
        REQUIRE(grid->has_lgr("OUTER"));
        REQUIRE(grid->has_lgr("INNER"));

        const rd::Grid *outer = grid->get_lgr("OUTER");
        const rd::Grid *inner = grid->get_lgr("INNER");

        THEN("OUTER (LGR_PARENT_KW empty) is hosted by the main grid") {
            REQUIRE(is_hosted_by(grid.get(), outer));
            REQUIRE_FALSE(is_hosted_by(outer, outer));
        }

        THEN("INNER is hosted by OUTER, not the main grid") {
            REQUIRE(is_hosted_by(outer, inner));
            REQUIRE_FALSE(is_hosted_by(grid.get(), inner));
        }
    }

    GIVEN("A GRID file with a one-element LGR_KW") {
        auto filename = dirname / "GRID_NAME_SIZE1.GRID";
        auto grid = load_grid_file_main_with_lgr(filename, 1, 1, 2);
        REQUIRE(grid != nullptr);

        THEN("The LGR is registered with the name from LGR_KW") {
            REQUIRE(grid->get_num_lgr() == 1);
            std::string name = grid->iget_lgr_name(0);
            REQUIRE_FALSE(name.empty());
            REQUIRE(name.back() != ' ');
            REQUIRE(grid->has_lgr(name));
        }

        const rd::Grid *lgr = grid->iget_lgr(0);
        REQUIRE(lgr != nullptr);

        THEN("The LGR is hosted by the main grid") {
            REQUIRE(is_hosted_by(grid.get(), lgr));
        }
    }

    GIVEN("A GRID file with a two-element LGR_KW") {
        auto filename = dirname / "GRID_NAME_SIZE2.GRID";
        auto grid = load_grid_file_with_lgr_parent(filename, "MYLGR", "");
        REQUIRE(grid != nullptr);

        THEN("LGR_KW[0] is used as the LGR name") {
            REQUIRE(grid->has_lgr("MYLGR"));
            REQUIRE(std::string(grid->iget_lgr_name(0)) == "MYLGR");
        }
    }

    GIVEN("A GRID file with LGR_KW[1] empty") {
        auto filename = dirname / "GRID_PARENT_EMPTY.GRID";
        auto grid = load_grid_file_with_lgr_parent(filename, "LGR1", "");
        REQUIRE(grid != nullptr);

        const rd::Grid *lgr = grid->get_lgr("LGR1");
        REQUIRE(lgr != nullptr);

        THEN("The LGR is hosted by the main grid (empty parent ignored)") {
            REQUIRE(is_hosted_by(grid.get(), lgr));
        }
    }

    GIVEN("A GRID file with LGR_KW[1] equal to the literal 'GLOBAL'") {
        auto filename = dirname / "GRID_PARENT_GLOBAL.GRID";
        auto grid =
            load_grid_file_with_lgr_parent(filename, "LGR1", GLOBAL_STRING);
        REQUIRE(grid != nullptr);

        const rd::Grid *lgr = grid->get_lgr("LGR1");
        REQUIRE(lgr != nullptr);

        THEN("'GLOBAL' is treated like an empty parent: hosted by main grid") {
            REQUIRE(is_hosted_by(grid.get(), lgr));
        }
    }

    GIVEN("A GRID file whose inner LGR_KW[1] names an outer LGR") {
        auto filename = dirname / "GRID_PARENT_NESTED.GRID";
        auto grid = load_grid_file_with_nested_lgr(filename, "OUTER", "INNER");
        REQUIRE(grid != nullptr);
        REQUIRE(grid->has_lgr("OUTER"));
        REQUIRE(grid->has_lgr("INNER"));

        const rd::Grid *outer = grid->get_lgr("OUTER");
        const rd::Grid *inner = grid->get_lgr("INNER");

        THEN("OUTER (LGR_KW size 1) is hosted by the main grid") {
            REQUIRE(is_hosted_by(grid.get(), outer));
        }

        THEN("INNER  is hosted by OUTER") {
            REQUIRE(is_hosted_by(outer, inner));
            REQUIRE_FALSE(is_hosted_by(grid.get(), inner));
        }
    }
}

TEST_CASE_METHOD(Tmpdir, "rd_grid_has_lgr name lookup", "[unittest]") {
    auto filename = dirname / "HAS_LGR.EGRID";
    auto grid =
        load_egrid_with_single_lgr(filename, 2, 2, 2, 1, 1, 1, 0, 0, 0, "LGR1");
    REQUIRE(grid != nullptr);

    SECTION("returns true for an existing LGR") {
        REQUIRE(grid->has_lgr("LGR1"));
    }

    SECTION("returns false for an unknown LGR name") {
        REQUIRE_FALSE(grid->has_lgr("NOPE"));
    }

    SECTION("strips leading and trailing spaces from the query") {
        REQUIRE(grid->has_lgr("  LGR1"));
        REQUIRE(grid->has_lgr("LGR1  "));
        REQUIRE(grid->has_lgr("  LGR1   "));
    }

    SECTION("does not strip non-space whitespace (tabs/newlines)") {
        REQUIRE_FALSE(grid->has_lgr("LGR1\t"));
        REQUIRE_FALSE(grid->has_lgr("\nLGR1"));
    }

    SECTION("does not strip interior whitespace") {
        REQUIRE_FALSE(grid->has_lgr("LG R1"));
    }

    SECTION("returns false for an empty / whitespace-only name") {
        REQUIRE_FALSE(grid->has_lgr(""));
        REQUIRE_FALSE(grid->has_lgr("   "));
    }
}
