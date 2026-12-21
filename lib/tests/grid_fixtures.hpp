#pragma once

/**
 * Shared test fixtures that build grids
 */

#include <array>
#include <cstddef>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <optional>

#include "detail/resdata/rd_grid_zcorn.hpp"
#include <resdata/FortIO.hpp>
#include <resdata/rd_endian_flip.hpp>
#include <resdata/rd_grid.hpp>
#include <resdata/rd_kw.hpp>
#include <resdata/rd_kw_magic.hpp>
#include <resdata/rd_type.hpp>

namespace fs = std::filesystem;

// File formats store dimensions as 32 bit ints
inline int to_file_int(size_t value) {
    if (value > static_cast<size_t>(std::numeric_limits<int>::max()))
        throw std::out_of_range("Value does not fit in an int");
    return static_cast<int>(value);
}

/*
 * -----------------------------------------------------------------------
 * writing helpers
 * -----------------------------------------------------------------------
 */

inline void write_empty_kw(ERT::FortIO &fortio, const char *name) {
    rd::KW kw{name, 0, RD_INT};
    kw.fwrite(fortio);
}

inline void write_egrid_filehead(ERT::FortIO &fortio,
                                 int dualp_flag = FILEHEAD_SINGLE_POROSITY) {
    std::vector<int> filehead_data(100, 0);
    filehead_data[FILEHEAD_VERSION_INDEX] = 3;
    filehead_data[FILEHEAD_YEAR_INDEX] = 2007;
    filehead_data[FILEHEAD_TYPE_INDEX] = FILEHEAD_GRIDTYPE_CORNERPOINT;
    filehead_data[FILEHEAD_DUALP_INDEX] = dualp_flag;
    filehead_data[FILEHEAD_ORGFORMAT_INDEX] = FILEHEAD_ORGTYPE_CORNERPOINT;
    rd::KW filehead{FILEHEAD_KW, std::move(filehead_data)};
    filehead.fwrite(fortio);
}

inline void write_egrid_gridhead(ERT::FortIO &fortio, size_t gnx, size_t gny,
                                 size_t gnz, int grid_nr) {
    std::vector<int> gridhead_data(GRIDHEAD_SIZE, 0);
    gridhead_data[GRIDHEAD_TYPE_INDEX] = GRIDHEAD_GRIDTYPE_CORNERPOINT;
    gridhead_data[GRIDHEAD_NX_INDEX] = to_file_int(gnx);
    gridhead_data[GRIDHEAD_NY_INDEX] = to_file_int(gny);
    gridhead_data[GRIDHEAD_NZ_INDEX] = to_file_int(gnz);
    gridhead_data[GRIDHEAD_NUMRES_INDEX] = 1;
    gridhead_data[GRIDHEAD_LGR_INDEX] = grid_nr;
    rd::KW kw{GRIDHEAD_KW, std::move(gridhead_data)};
    kw.fwrite(fortio);
}

inline void write_egrid_grid_body(rd::Grid *grid, ERT::FortIO &fortio) {
    auto coord = grid->alloc_coord_kw();
    coord->fwrite(fortio);
    auto zcorn = grid->alloc_zcorn_kw();
    zcorn->fwrite(fortio);
    auto actnum = grid->alloc_actnum_kw();
    actnum->fwrite(fortio);
}

inline void write_int_kw(ERT::FortIO &fortio, const char *name,
                         const int *values, size_t size) {
    rd::KW kw{name, std::vector<int>(values, values + size)};
    kw.fwrite(fortio);
}

inline void write_int_kw(ERT::FortIO &fortio, const char *name,
                         const std::vector<int> &values) {
    write_int_kw(fortio, name, values.data(), values.size());
}

inline void write_int_kw(ERT::FortIO &fortio, const std::string &name,
                         const std::vector<int> &values) {
    write_int_kw(fortio, name.c_str(), values.data(), values.size());
}

inline void write_float_kw(ERT::FortIO &fortio, const char *name,
                           const float *values, size_t size) {
    rd::KW kw{name, std::vector<float>(values, values + size)};
    kw.fwrite(fortio);
}

inline void write_char8_kw(ERT::FortIO &fortio, const char *name,
                           std::initializer_list<std::string> values) {
    rd::KW kw{name, values};
    kw.fwrite(fortio);
}

inline void write_nnc_pair_section(ERT::FortIO &fortio, int lgr_nr,
                                   const char *first_kw, const char *second_kw,
                                   const std::vector<int> &first,
                                   const std::vector<int> &second) {
    if (first.empty())
        return;
    std::vector<int> nnchead_data(NNCHEAD_SIZE, 0);
    nnchead_data[NNCHEAD_NUMNNC_INDEX] = static_cast<int>(first.size());
    nnchead_data[NNCHEAD_LGR_INDEX] = lgr_nr;
    rd::KW nnchead{NNCHEAD_KW, std::move(nnchead_data)};
    nnchead.fwrite(fortio);
    write_int_kw(fortio, first_kw, first);
    write_int_kw(fortio, second_kw, second);
}

inline void write_lgr_egrid_section(ERT::FortIO &fortio,
                                    const std::string &name,
                                    const std::string &parent, int grid_nr,
                                    const rd_grid_ptr &lgr,
                                    size_t host_global) {
    write_char8_kw(fortio, LGR_KW, {name});
    write_char8_kw(fortio, LGR_PARENT_KW, {parent});
    write_egrid_gridhead(fortio, lgr->get_nx(), lgr->get_ny(), lgr->get_nz(),
                         grid_nr);
    write_egrid_grid_body(lgr.get(), fortio);

    const size_t lgr_size = lgr->get_global_size();
    std::vector<int> hostnum(lgr_size, static_cast<int>(host_global));
    write_int_kw(fortio, HOSTNUM_KW, hostnum);

    write_empty_kw(fortio, ENDGRID_KW);
    write_empty_kw(fortio, ENDLGR_KW);
}

/** Unit-cube corners in ZCORN order (z varies slowest). */
inline constexpr float UNIT_CELL_CORNERS[24] = {
    0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0, 0, 0, 1, 1, 0, 1, 0, 1, 1, 1, 1, 1,
};

inline void write_grid_dimens(ERT::FortIO &fortio, size_t nx, size_t ny,
                              size_t nz) {
    const int dims[3] = {to_file_int(nx), to_file_int(ny), to_file_int(nz)};
    write_int_kw(fortio, DIMENS_KW, dims, 3);
}

inline void write_grid_radial_false(ERT::FortIO &fortio) {
    write_char8_kw(fortio, RADIAL_KW, {"FALSE"});
}

inline void write_grid_mapunits(ERT::FortIO &fortio) {
    write_char8_kw(fortio, MAPUNITS_KW, {"METRES"});
}

inline void write_grid_gridunit(ERT::FortIO &fortio) {
    write_char8_kw(fortio, GRIDUNIT_KW, {"METRES", ""});
}

inline void write_grid_cell(ERT::FortIO &fortio, size_t i, size_t j, size_t k,
                            size_t global_index, int host_cell,
                            const float corners[24]) {
    const int coords[7] = {to_file_int(i + 1),
                           to_file_int(j + 1),
                           to_file_int(k + 1),
                           to_file_int(global_index + 1),
                           1,
                           host_cell,
                           0};
    write_int_kw(fortio, COORDS_KW, coords, 7);
    write_float_kw(fortio, CORNERS_KW, corners, 24);
}

inline ERT::FortIO make_fortio_writer(const fs::path &filename,
                                      bool fmt = false) {
    return {filename.string(), std::ios_base::out, fmt,
            fmt ? false : RD_ENDIAN_FLIP};
}

inline rd_grid_ptr build_grdecl_grid(size_t nx, size_t ny, size_t nz,
                                     rd::KW *zcorn, rd::KW *coord,
                                     rd::KW *actnum = nullptr) {
    return rd_grid_ptr(
        rd_grid_alloc_GRDECL_kw(nx, ny, nz, zcorn, coord, actnum, nullptr));
}

inline void set_pillar(std::vector<float> &coord_data, size_t pillar, float tx,
                       float ty, float tz, float bx, float by, float bz) {
    const size_t off = 6 * pillar;
    coord_data.at(off + 0) = tx;
    coord_data.at(off + 1) = ty;
    coord_data.at(off + 2) = tz;
    coord_data.at(off + 3) = bx;
    coord_data.at(off + 4) = by;
    coord_data.at(off + 5) = bz;
}

inline void set_pillar(rd::KW *coord_kw, size_t pillar, float tx, float ty,
                       float tz, float bx, float by, float bz) {
    set_pillar(coord_kw->get_vector<float>(), pillar, tx, ty, tz, bx, by, bz);
}

/*
 * -----------------------------------------------------------------------
 * Test data generators
 * -----------------------------------------------------------------------
 */

/**
 * Generates a grid, using the rd_grid_alloc_GRDECL_kw constructor,
 * with the x,y,z coordinates of the 0th corner of the ijkth cel is
 * i,j,k. In other words this is a grid where the corners are on the
 * whole numbers.
 *
 * Takes a vector of i,j,k,c,z tuples which changes the corner c of cell
 * at i,j,k z value.
 */
inline rd_grid_ptr generate_coordkw_grid(
    size_t num_x, size_t num_y, size_t num_z,
    const std::vector<std::tuple<size_t, size_t, size_t, size_t, double>>
        &z_vector) {
    std::vector<float> coord_data(RD_GRID_COORD_SIZE(num_x, num_y), 0.0f);
    std::vector<float> zcorn_data(RD_GRID_ZCORN_SIZE(num_x, num_y, num_z),
                                  0.0f);

    for (size_t j = 0; j < num_y; j++) {
        for (size_t i = 0; i < num_x; i++) {
            const auto fi = static_cast<float>(i);
            const auto fj = static_cast<float>(j);
            set_pillar(coord_data, i + j * num_x, fi, fj, -1, fi, fj, -1);

            for (size_t k = 0; k < num_z; k++) {
                for (size_t c = 0; c < 4; c++) {
                    size_t zi1 = rd::grid_zcorn_index(num_x, num_y, i, j, k, c);
                    size_t zi2 =
                        rd::grid_zcorn_index(num_x, num_y, i, j, k, c + 4);

                    double z1 = static_cast<double>(k);
                    double z2 = static_cast<double>(k + 1);

                    zcorn_data[zi1] = static_cast<float>(z1);
                    zcorn_data[zi2] = static_cast<float>(z2);
                }
            }
        }
    }

    for (const auto &[i, j, k, c, z] : z_vector) {
        auto index = rd::grid_zcorn_index(num_x, num_y, i, j, k, c);
        zcorn_data[index] = static_cast<float>(z);
    }

    rd::KW coord_kw{COORD_KW, std::move(coord_data)};
    rd::KW zcorn_kw{ZCORN_KW, std::move(zcorn_data)};

    return rd_grid_ptr(rd_grid_alloc_GRDECL_kw(num_x, num_y, num_z, &zcorn_kw,
                                               &coord_kw, nullptr, nullptr));
}

/**
 * Writes an EGRID file with a single LGR. The main grid is an nx*ny*nz regular
 * grid, and the LGR is a lgr_nx*lgr_ny*lgr_nz regular grid in the
 * host cell at (host_i, host_j, host_k) of the main grid.
 */
inline void write_egrid_with_single_lgr(
    const fs::path &filename, size_t nx, size_t ny, size_t nz, size_t lgr_nx,
    size_t lgr_ny, size_t lgr_nz, size_t host_i, size_t host_j, size_t host_k,
    const std::string &lgr_name, const float *mapaxes = nullptr,
    const std::vector<int> &nncg = {}, const std::vector<int> &nncl = {},
    std::optional<int> hostnum_override = std::nullopt, int lgr_grid_nr = 1,
    int nnc_lgr_nr = 1) {
    auto main_grid =
        rd::Grid::make_rectangular(nx, ny, nz, 1.0, 1.0, 1.0, nullptr);
    auto lgr_grid = rd::Grid::make_rectangular(
        lgr_nx, lgr_ny, lgr_nz, 1.0 / static_cast<double>(lgr_nx),
        1.0 / static_cast<double>(lgr_ny), 1.0 / static_cast<double>(lgr_nz),
        nullptr);

    size_t host_global_index = host_i + host_j * nx + host_k * nx * ny;

    if (hostnum_override.has_value())
        host_global_index = hostnum_override.value();

    auto fortio = make_fortio_writer(filename);

    write_egrid_filehead(fortio);

    if (mapaxes != nullptr)
        write_float_kw(fortio, MAPAXES_KW, mapaxes, 6);

    write_egrid_gridhead(fortio, nx, ny, nz, 0);
    write_egrid_grid_body(main_grid.get(), fortio);
    write_empty_kw(fortio, ENDGRID_KW);

    write_lgr_egrid_section(fortio, lgr_name, "", lgr_grid_nr, lgr_grid,
                            host_global_index + 1);
    write_nnc_pair_section(fortio, nnc_lgr_nr, NNCG_KW, NNCL_KW, nncg, nncl);
}

/**
 * Writes an EGRID file with a main grid, and an outer LGR with a second inner
 * LGR nested inside. The main grid is an nx*ny*nz regular grid
 * the outer LGR is in (host_i, host_j, host_k) with
 * outer_nx*outer_ny*outer_nz cells, and the inner LGR is in
 * (inner_host_i, inner_host_j, inner_host_k) with
 * inner_nx*inner_ny*inner_nz cells.
 */
inline void write_egrid_with_nested_lgr(
    const fs::path &filename, size_t nx, size_t ny, size_t nz, size_t host_i,
    size_t host_j, size_t host_k, size_t outer_nx, size_t outer_ny,
    size_t outer_nz, const std::string &outer_name, size_t inner_host_i,
    size_t inner_host_j, size_t inner_host_k, size_t inner_nx, size_t inner_ny,
    size_t inner_nz, const std::string &inner_name) {
    auto main_grid =
        rd::Grid::make_rectangular(nx, ny, nz, 1.0, 1.0, 1.0, nullptr);
    auto outer_grid = rd::Grid::make_rectangular(
        outer_nx, outer_ny, outer_nz, 1.0 / static_cast<double>(outer_nx),
        1.0 / static_cast<double>(outer_ny),
        1.0 / static_cast<double>(outer_nz), nullptr);
    auto inner_grid = rd::Grid::make_rectangular(
        inner_nx, inner_ny, inner_nz,
        1.0 / static_cast<double>(outer_nx * inner_nx),
        1.0 / static_cast<double>(outer_ny * inner_ny),
        1.0 / static_cast<double>(outer_nz * inner_nz), nullptr);

    const size_t outer_host_global = host_i + host_j * nx + host_k * nx * ny;
    const size_t inner_host_global = inner_host_i + inner_host_j * outer_nx +
                                     inner_host_k * outer_nx * outer_ny;

    auto fortio = make_fortio_writer(filename);

    write_egrid_filehead(fortio);
    write_egrid_gridhead(fortio, nx, ny, nz, 0);
    write_egrid_grid_body(main_grid.get(), fortio);
    write_empty_kw(fortio, ENDGRID_KW);

    write_lgr_egrid_section(fortio, outer_name, "", 1, outer_grid,
                            outer_host_global + 1);
    write_lgr_egrid_section(fortio, inner_name, outer_name, 2, inner_grid,
                            inner_host_global + 1);
}

/**
 * Writes an EGRID file with a main grid and two LGRs that refine
 * two different host cells of the main grid, optionally followed by an
 * amalgamated NNC section (NNCHEADA + NNA1 + NNA2) connecting cells of
 * lgr1 to cells of lgr2.
 */
inline void write_egrid_with_two_lgrs_and_amalgamated_nnc(
    const fs::path &filename, size_t nx, size_t ny, size_t nz,
    const std::string &lgr1_name, size_t host1_i, size_t host1_j,
    size_t host1_k, const std::string &lgr2_name, size_t host2_i,
    size_t host2_j, size_t host2_k, const std::vector<int> &nna1,
    const std::vector<int> &nna2) {
    auto main_grid =
        rd::Grid::make_rectangular(nx, ny, nz, 1.0, 1.0, 1.0, nullptr);
    auto lgr1_grid =
        rd::Grid::make_rectangular(2, 2, 2, 0.5, 0.5, 0.5, nullptr);
    auto lgr2_grid =
        rd::Grid::make_rectangular(2, 2, 2, 0.5, 0.5, 0.5, nullptr);

    const size_t host1_global = host1_i + host1_j * nx + host1_k * nx * ny;
    const size_t host2_global = host2_i + host2_j * nx + host2_k * nx * ny;

    auto fortio = make_fortio_writer(filename);

    write_egrid_filehead(fortio);
    write_egrid_gridhead(fortio, nx, ny, nz, 0);
    write_egrid_grid_body(main_grid.get(), fortio);
    write_empty_kw(fortio, ENDGRID_KW);

    write_lgr_egrid_section(fortio, lgr1_name, "", 1, lgr1_grid,
                            host1_global + 1);
    write_lgr_egrid_section(fortio, lgr2_name, "", 2, lgr2_grid,
                            host2_global + 1);

    if (!nna1.empty()) {
        std::vector<int> nncheada_data(NNCHEAD_SIZE, 0);
        nncheada_data[NNCHEADA_ILOC1_INDEX] = 1;
        nncheada_data[NNCHEADA_ILOC2_INDEX] = 2;
        rd::KW nncheada_kw{NNCHEADA_KW, std::move(nncheada_data)};
        nncheada_kw.fwrite(fortio);
        write_int_kw(fortio, NNA1_KW, nna1);
        write_int_kw(fortio, NNA2_KW, nna2);
    }
}

/**
 * Writes an EGRID file with a CORSNUM keyword describing coarse
 * cell groups. The grid is an nx*ny*nz rectangular grid with unit cells.
 *
 * corsnum must have nx*ny*nz entries. A value of 0 means the cell is
 * not part of any coarse group; positive values identify (1-based) the
 * coarse group the cell belongs to.
 *
 * actnum, if non-null, must also have nx*ny*nz entries. If null, all
 * cells are treated as active.
 */
inline void write_egrid_with_coarse_groups(const fs::path &filename, size_t nx,
                                           size_t ny, size_t nz,
                                           const int *corsnum,
                                           const int *actnum = nullptr) {
    auto grid = rd::Grid::make_rectangular(nx, ny, nz, 1.0, 1.0, 1.0, actnum);

    auto fortio = make_fortio_writer(filename);

    write_egrid_filehead(fortio);
    write_egrid_gridhead(fortio, nx, ny, nz, 0);
    write_egrid_grid_body(grid.get(), fortio);
    write_int_kw(fortio, CORSNUM_KW, corsnum, nx * ny * nz);
    write_empty_kw(fortio, ENDGRID_KW);
}

/**
 * Writes a single-grid dual-porosity EGRID file for an nx*ny*nz regular
 * grid. Optionally writes a CORSNUM keyword (coarse cell groups) and/or
 * a NNCHEAD + NNC1 + NNC2 self-NNC section.
 */
inline void write_egrid_dual_porosity(const fs::path &filename, size_t nx,
                                      size_t ny, size_t nz, const int *actnum,
                                      const std::vector<int> &nnc1 = {},
                                      const std::vector<int> &nnc2 = {},
                                      const int *corsnum = nullptr) {
    auto grid = rd::Grid::make_rectangular(nx, ny, nz, 1.0, 1.0, 1.0, nullptr);

    auto fortio = make_fortio_writer(filename);

    write_egrid_filehead(fortio, FILEHEAD_DUAL_POROSITY);
    write_egrid_gridhead(fortio, nx, ny, nz, 0);

    auto coord = grid->alloc_coord_kw();
    coord->fwrite(fortio);
    auto zcorn = grid->alloc_zcorn_kw();
    zcorn->fwrite(fortio);

    const size_t size = nx * ny * nz;
    write_int_kw(fortio, ACTNUM_KW, actnum, size);

    if (corsnum != nullptr)
        write_int_kw(fortio, CORSNUM_KW, corsnum, size);

    write_empty_kw(fortio, ENDGRID_KW);

    write_nnc_pair_section(fortio, 0, NNC1_KW, NNC2_KW, nnc1, nnc2);
}

/**
 * Builds the 24 CORNERS floats for an extruded unit-cube cell at (i,j)
 * with the given z-range [z0, z1], in ZCORN order (z slowest).
 */
inline std::array<float, 24> extruded_unit_corners(size_t i, size_t j, float z0,
                                                   float z1) {
    const float x0 = static_cast<float>(i);
    const float x1 = static_cast<float>(i + 1);
    const float y0 = static_cast<float>(j);
    const float y1 = static_cast<float>(j + 1);
    return {{
        x0, y0, z0, x1, y0, z0, x0, y1, z0, x1, y1, z0,
        x0, y0, z1, x1, y0, z1, x0, y1, z1, x1, y1, z1,
    }};
}

/**
 * Specification of a single LGR section inside a .GRID file.
 *
 * If emit_parent is false the LGR_KW is written as a single-element
 * keyword [lgr_name] (no parent specified). If emit_parent is true
 * the LGR_KW has two elements [lgr_name, parent_name]; an empty
 * parent_name, or "GLOBAL", is interpreted as
 * "parent is the main grid", while any other name must refer to a
 * previously defined LGR (nested LGR).
 */
struct LgrGrid {
    std::string lgr_name;
    std::string parent_name = "";
    bool emit_parent = false;
    size_t nx = 1, ny = 1, nz = 1;
    int host_cell = 1;
};

/**
 * Writes a minimal single-porosity .GRID file with an nx*ny*nz
 * main grid (unit cells, z-range [k, k+1]) and zero or more
 * LGR sections. If mapaxes is non-null a MAPAXES keyword is emitted
 * between MAPUNITS and GRIDUNIT. LGR cells are written as 1x1x1.
 */
inline void write_grid_file_with_lgrs(const fs::path &filename, size_t nx,
                                      size_t ny, size_t nz,
                                      const std::vector<LgrGrid> &lgrs = {},
                                      const float *mapaxes = nullptr) {
    auto fortio = make_fortio_writer(filename);

    write_grid_dimens(fortio, nx, ny, nz);
    write_grid_mapunits(fortio);
    if (mapaxes)
        write_float_kw(fortio, MAPAXES_KW, mapaxes, 6);
    write_grid_gridunit(fortio);
    write_grid_radial_false(fortio);

    size_t global = 0;
    for (size_t k = 0; k < nz; k++)
        for (size_t j = 0; j < ny; j++)
            for (size_t i = 0; i < nx; i++) {
                auto corners = extruded_unit_corners(
                    i, j, static_cast<float>(k), static_cast<float>(k + 1));
                write_grid_cell(fortio, i, j, k, global++, 0, corners.data());
            }

    for (const auto &lgr : lgrs) {
        if (lgr.emit_parent)
            write_char8_kw(fortio, LGR_KW, {lgr.lgr_name, lgr.parent_name});
        else
            write_char8_kw(fortio, LGR_KW, {lgr.lgr_name});

        write_grid_dimens(fortio, lgr.nx, lgr.ny, lgr.nz);
        write_grid_radial_false(fortio);
        size_t lgr_global = 0;
        for (size_t k = 0; k < lgr.nz; k++)
            for (size_t j = 0; j < lgr.ny; j++)
                for (size_t i = 0; i < lgr.nx; i++)
                    write_grid_cell(fortio, i, j, k, lgr_global++,
                                    lgr.host_cell, UNIT_CELL_CORNERS);
    }
}

/**
 * Writes a minimal 1x1x1 single-porosity .GRID file (no LGR) that contains
 * a valid MAPAXES keyword in the main grid section.
 */
inline void write_grid_file_with_mapaxes(const fs::path &filename,
                                         const float *mapaxes) {
    auto fortio = make_fortio_writer(filename);

    write_grid_dimens(fortio, 1, 1, 1);
    write_grid_mapunits(fortio);
    write_float_kw(fortio, MAPAXES_KW, mapaxes, 6);
    write_grid_gridunit(fortio);
    write_grid_radial_false(fortio);

    // COORDS-5 (no host-cell field) is the minimal variant accepted
    // when no LGR follows.
    const int coords5[5] = {1, 1, 1, 1, 1};
    write_int_kw(fortio, COORDS_KW, coords5, 5);
    write_float_kw(fortio, CORNERS_KW, UNIT_CELL_CORNERS, 24);
}

/**
 * Writes a minimal EGRID file with one LGR but WITHOUT an LGR_PARENT_KW
 */
inline void
write_egrid_with_single_lgr_no_parent_kw(const fs::path &filename,
                                         const std::string &lgr_name) {
    auto main_grid =
        rd::Grid::make_rectangular(2, 2, 2, 1.0, 1.0, 1.0, nullptr);
    auto lgr_grid = rd::Grid::make_rectangular(1, 1, 1, 1.0, 1.0, 1.0, nullptr);

    auto fortio = make_fortio_writer(filename, false);
    write_egrid_filehead(fortio);
    write_egrid_gridhead(fortio, 2, 2, 2, 0);
    write_egrid_grid_body(main_grid.get(), fortio);
    write_empty_kw(fortio, ENDGRID_KW);

    rd::KW{LGR_KW, {lgr_name}}.fwrite(fortio);

    // Deliberately NO LGR_PARENT_KW here.

    write_egrid_gridhead(fortio, 1, 1, 1, 1);
    write_egrid_grid_body(lgr_grid.get(), fortio);

    rd::KW hostnum_kw{HOSTNUM_KW, std::vector<int>{1}};
    hostnum_kw.fwrite(fortio);

    write_empty_kw(fortio, ENDGRID_KW);
    write_empty_kw(fortio, ENDLGR_KW);
}

/**
 * Writes a minimal formatted .FEGRID file (formatted EGRID) for a 1x1x1
 * single-cell rectangular grid.
 */
inline void write_fegrid_minimal(const fs::path &filename) {
    auto grid = rd::Grid::make_rectangular(1, 1, 1, 1.0, 1.0, 1.0, nullptr);

    auto fortio = make_fortio_writer(filename, /*fmt=*/true);

    write_egrid_filehead(fortio);
    write_egrid_gridhead(fortio, 1, 1, 1, 0);
    write_egrid_grid_body(grid.get(), fortio);
    write_empty_kw(fortio, ENDGRID_KW);
}
/**
 * Builds a 1x1x1 grid from 8 arbitrary corner coordinates.
 *
 * Corners are ordered according to EGRID ZCORN:
 *   0: (i_min, j_min, top)     4: (i_min, j_min, bottom)
 *   1: (i_max, j_min, top)     5: (i_max, j_min, bottom)
 *   2: (i_min, j_max, top)     6: (i_min, j_max, bottom)
 *   3: (i_max, j_max, top)     7: (i_max, j_max, bottom)
 */
inline rd_grid_ptr build_single_cell_grid(const double corners[8][3],
                                          int actnum_value = 1) {
    const size_t nx = 1, ny = 1, nz = 1;
    std::vector<float> coord_data(RD_GRID_COORD_SIZE(nx, ny), 0.0f);
    std::vector<float> zcorn_data(RD_GRID_ZCORN_SIZE(nx, ny, nz), 0.0f);

    // The four pillars are at (i,j) in {0,1}x{0,1}; pillar layout is
    // 6*(i + j*(nx+1)).
    static const int top_corner[4] = {0, 1, 2, 3};
    static const int bot_corner[4] = {4, 5, 6, 7};
    for (size_t j = 0; j <= 1; ++j) {
        for (size_t i = 0; i <= 1; ++i) {
            size_t pillar = i + j * (nx + 1);
            int top = top_corner[i + 2 * j];
            int bot = bot_corner[i + 2 * j];
            set_pillar(coord_data, pillar, static_cast<float>(corners[top][0]),
                       static_cast<float>(corners[top][1]),
                       static_cast<float>(corners[top][2]),
                       static_cast<float>(corners[bot][0]),
                       static_cast<float>(corners[bot][1]),
                       static_cast<float>(corners[bot][2]));
        }
    }

    for (size_t c = 0; c < 8; ++c) {
        size_t zi = rd::grid_zcorn_index(nx, ny, 0, 0, 0, c);
        zcorn_data[zi] = static_cast<float>(corners[c][2]);
    }

    rd::KW coord_kw{COORD_KW, std::move(coord_data)};
    rd::KW zcorn_kw{ZCORN_KW, std::move(zcorn_data)};
    rd::KW actnum_kw{ACTNUM_KW, std::vector<int>(nx * ny * nz, actnum_value)};

    return build_grdecl_grid(nx, ny, nz, &zcorn_kw, &coord_kw, &actnum_kw);
}

inline rd_grid_ptr load_egrid_with_single_lgr(
    const fs::path &filename, size_t nx, size_t ny, size_t nz, size_t lgr_nx,
    size_t lgr_ny, size_t lgr_nz, size_t host_i, size_t host_j, size_t host_k,
    const std::string &lgr_name, const float *mapaxes = nullptr,
    const std::vector<int> &nncg = {}, const std::vector<int> &nncl = {}) {
    write_egrid_with_single_lgr(filename, nx, ny, nz, lgr_nx, lgr_ny, lgr_nz,
                                host_i, host_j, host_k, lgr_name, mapaxes, nncg,
                                nncl);
    return rd::Grid::read(filename);
}

inline rd_grid_ptr load_egrid_with_nested_lgr(
    const fs::path &filename, size_t nx, size_t ny, size_t nz, size_t host_i,
    size_t host_j, size_t host_k, size_t outer_nx, size_t outer_ny,
    size_t outer_nz, const std::string &outer_name, size_t inner_host_i,
    size_t inner_host_j, size_t inner_host_k, size_t inner_nx, size_t inner_ny,
    size_t inner_nz, const std::string &inner_name) {
    write_egrid_with_nested_lgr(filename, nx, ny, nz, host_i, host_j, host_k,
                                outer_nx, outer_ny, outer_nz, outer_name,
                                inner_host_i, inner_host_j, inner_host_k,
                                inner_nx, inner_ny, inner_nz, inner_name);
    return rd::Grid::read(filename);
}

inline rd_grid_ptr load_egrid_with_two_lgrs_and_amalgamated_nnc(
    const fs::path &filename, size_t nx, size_t ny, size_t nz,
    const std::string &lgr1_name, size_t host1_i, size_t host1_j,
    size_t host1_k, const std::string &lgr2_name, size_t host2_i,
    size_t host2_j, size_t host2_k, const std::vector<int> &nna1,
    const std::vector<int> &nna2) {
    write_egrid_with_two_lgrs_and_amalgamated_nnc(
        filename, nx, ny, nz, lgr1_name, host1_i, host1_j, host1_k, lgr2_name,
        host2_i, host2_j, host2_k, nna1, nna2);
    return rd::Grid::read(filename);
}

inline rd_grid_ptr load_egrid_with_coarse_groups(const fs::path &filename,
                                                 size_t nx, size_t ny,
                                                 size_t nz, const int *corsnum,
                                                 const int *actnum = nullptr) {
    write_egrid_with_coarse_groups(filename, nx, ny, nz, corsnum, actnum);
    return rd::Grid::read(filename);
}

inline rd_grid_ptr load_egrid_dual_porosity(const fs::path &filename, size_t nx,
                                            size_t ny, size_t nz,
                                            const int *actnum,
                                            const std::vector<int> &nnc1 = {},
                                            const std::vector<int> &nnc2 = {}) {
    write_egrid_dual_porosity(filename, nx, ny, nz, actnum, nnc1, nnc2);
    return rd::Grid::read(filename);
}

inline rd_grid_ptr load_egrid_dual_porosity_with_coarse_groups(
    const fs::path &filename, size_t nx, size_t ny, size_t nz,
    const int *actnum, const int *corsnum) {
    write_egrid_dual_porosity(filename, nx, ny, nz, actnum, {}, {}, corsnum);
    return rd::Grid::read(filename);
}

/**
 * A minimal Grid containing a 1x1x1 main grid
 * and a 1x1x1 LGR.
 *
 * A parent_name of "" or "GLOBAL" is treated as "no parent".
 * Any other non-empty value must match an existing grid name (nested LGRs).
 */
inline rd_grid_ptr load_grid_file_with_lgr_parent(const fs::path &filename,
                                                  const char *lgr_name,
                                                  const char *parent_name) {
    write_grid_file_with_lgrs(
        filename, 1, 1, 1, {LgrGrid{lgr_name, parent_name, true, 1, 1, 1, 1}});
    return rd::Grid::read(filename);
}

inline rd_grid_ptr load_grid_file_with_mapaxes(const fs::path &filename,
                                               const float *mapaxes) {
    write_grid_file_with_mapaxes(filename, mapaxes);
    return rd::Grid::read(filename);
}

inline rd_grid_ptr load_grid_file_main_with_lgr(const fs::path &filename,
                                                size_t nx, size_t ny,
                                                size_t nz) {
    write_grid_file_with_lgrs(filename, nx, ny, nz,
                              {LgrGrid{"LGR1", "", false, 1, 1, 1, 1}});
    return rd::Grid::read(filename);
}

/**
 * A Grid with a 1x1x1 main grid, and a 1x1x1
 * outer LGR and a 1x1x1 inner LGR whose
 * LGR_KW has two elements so the parent name is set to outer_name.
 */
inline rd_grid_ptr load_grid_file_with_nested_lgr(const fs::path &filename,
                                                  const char *outer_name,
                                                  const char *inner_name) {
    write_grid_file_with_lgrs(
        filename, 1, 1, 1,
        {LgrGrid{outer_name, "", false, 1, 1, 1, 1},
         LgrGrid{inner_name, outer_name, true, 1, 1, 1, 1}});
    return rd::Grid::read(filename);
}

inline rd_grid_ptr load_fegrid_minimal(const fs::path &filename) {
    write_fegrid_minimal(filename);
    return rd::Grid::read(filename);
}

struct LabeledGrid {
    std::string label;
    rd_grid_ptr grid;
};

inline std::vector<LabeledGrid> build_all_grids(const fs::path &dirname) {
    std::vector<LabeledGrid> grids;

    grids.push_back(
        {"rect-2x2x2", rd::Grid::make_rectangular(2, 2, 2, 1, 1, 1, nullptr)});

    {
        int actnum[8] = {1, 1, 1, 1, 0, 1, 1, 1};
        grids.push_back({"rect-2x2x2-inactive",
                         rd::Grid::make_rectangular(2, 2, 2, 1, 1, 1, actnum)});
    }

    grids.push_back(
        {"rect-3x3x3", rd::Grid::make_rectangular(3, 3, 3, 1, 1, 1, nullptr)});

    grids.push_back({"coordkw-perturbed",
                     generate_coordkw_grid(2, 2, 2, {{1, 1, 1, 7, 42.0}})});

    grids.push_back({"egrid-single-lgr", load_egrid_with_single_lgr(
                                             dirname / "ALL_GRIDS_LGR.EGRID", 3,
                                             3, 3, 2, 2, 2, 1, 1, 1, "LGR1")});

    grids.push_back({"egrid-nested-lgr",
                     load_egrid_with_nested_lgr(
                         dirname / "ALL_GRIDS_NESTED.EGRID", 3, 3, 3, 1, 1, 1,
                         2, 2, 2, "OUTER", 0, 0, 0, 2, 2, 2, "INNER")});

    {
        std::vector<int> nna1 = {1, 2};
        std::vector<int> nna2 = {1, 2};
        grids.push_back({"egrid-amalgamated-lgrs",
                         load_egrid_with_two_lgrs_and_amalgamated_nnc(
                             dirname / "ALL_GRIDS_AMALG.EGRID", 3, 3, 3, "LGR1",
                             0, 0, 0, "LGR2", 2, 2, 2, nna1, nna2)});
    }

    {
        const size_t nx = 2, ny = 2, nz = 2;
        std::vector<int> corsnum(nx * ny * nz, 0);
        corsnum[0] = 1;
        corsnum[1] = 1;
        grids.push_back(
            {"egrid-coarse",
             load_egrid_with_coarse_groups(dirname / "ALL_GRIDS_CORSNUM.EGRID",
                                           nx, ny, nz, corsnum.data())});
    }

    {
        const size_t nx = 2, ny = 2, nz = 2;
        std::vector<int> actnum(nx * ny * nz,
                                CELL_ACTIVE_MATRIX | CELL_ACTIVE_FRACTURE);
        grids.push_back(
            {"egrid-dual-porosity",
             load_egrid_dual_porosity(dirname / "ALL_GRIDS_DUALP.EGRID", nx, ny,
                                      nz, actnum.data())});
    }

    {
        const size_t nx = 2, ny = 2, nz = 2;
        const size_t size = nx * ny * nz;
        std::vector<int> actnum(size,
                                CELL_ACTIVE_MATRIX | CELL_ACTIVE_FRACTURE);
        std::vector<int> corsnum(size, 0);
        corsnum[0] = 1;
        corsnum[1] = 1;
        grids.push_back({"egrid-dual-porosity-with-coarse",
                         load_egrid_dual_porosity_with_coarse_groups(
                             dirname / "ALL_GRIDS_DUALP_CORS.EGRID", nx, ny, nz,
                             actnum.data(), corsnum.data())});
    }

    grids.push_back(
        {"fegrid-minimal", load_fegrid_minimal(dirname / "ALL_GRIDS.FEGRID")});

    {
        float mapaxes[6] = {1.0f, 11.0f, 1.0f, 1.0f, 11.0f, 1.0f};
        grids.push_back(
            {"grid-mapaxes", load_grid_file_with_mapaxes(
                                 dirname / "ALL_GRIDS_MAPAXES.GRID", mapaxes)});
    }

    grids.push_back(
        {"grid-lgr-parent",
         load_grid_file_with_lgr_parent(dirname / "ALL_GRIDS_LGRPARENT.GRID",
                                        "LGR1", "GLOBAL")});

    grids.push_back({"grid-main-with-lgr",
                     load_grid_file_main_with_lgr(
                         dirname / "ALL_GRIDS_MAIN_LGR.GRID", 1, 1, 2)});

    grids.push_back(
        {"grid-nested-lgr",
         load_grid_file_with_nested_lgr(dirname / "ALL_GRIDS_GRID_NESTED.GRID",
                                        "OUTER", "INNER")});

    return grids;
}
