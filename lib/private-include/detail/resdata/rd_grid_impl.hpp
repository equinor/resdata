#pragma once

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <resdata/rd_kw_magic.hpp>

#include <resdata/rd_grid.hpp>

namespace rd {

/** What a grid read from an Eclipse file knows beyond its geometry and
    actnum. Everything here is derived from the arrays read from the file or
    sparse; a plain GRDECL grid has none of it. */
struct EclipseData {
    static constexpr size_t no_cell = std::numeric_limits<size_t>::max();

    int dualp_flag = FILEHEAD_SINGLE_POROSITY;

    /** The coarse groups with their zero based, file supplied group number,
        sorted by number. Group numbers may be sparse. Empty when the grid has
        no coarse cells. */
    std::vector<std::pair<int, rd_coarse_cell_ptr>> coarse_cells;
    /** A maximal range of consecutive global indices in one coarse group;
        group is an index into coarse_cells. */
    struct CoarseRun {
        size_t begin;
        size_t end;
        size_t group;
    };
    /** The runs of all the coarse groups, sorted by begin. */
    std::vector<CoarseRun> coarse_runs;

    /** The host cell of each cell in an LGR, no_cell for normal cells. Empty
        for grids which are not LGRs. */
    std::vector<size_t> host_cell;
    /** The LGR refining a host cell, only for cells which are refined. */
    std::unordered_map<size_t, const rd::Grid *> cell_lgr;

    std::optional<std::string> parent_name;
    std::unordered_map<std::string, rd::Grid *> children;
    const rd::Grid *parent_grid = nullptr;

    /** The LGRs in order of occurrence in the file; only for the main grid. */
    std::vector<rd_grid_ptr> LGR_list;
    /** Maps LGR-nr for EGRID files to index into the LGR_list. */
    std::vector<size_t> lgr_index_map;
    std::unordered_map<std::string, rd::Grid *> LGR_hash;
    /** i1,i2, j1,j2, k1,k2 of the parent grid region containing this lgr,
        inclusive and zero offset. */
    int parent_box[6] = {0, 0, 0, 0, 0, 0};

    /** Non neighbour connections, only for cells with any. */
    std::unordered_map<size_t, nnc_info_ptr> nnc;

    /** The index into coarse_cells of the group of the cell, or nullopt when
        the cell is not coarsened. */
    std::optional<size_t> coarse_index_of(size_t global_index) const {
        auto it = std::upper_bound(coarse_runs.begin(), coarse_runs.end(),
                                   global_index,
                                   [](size_t index, const CoarseRun &run) {
                                       return index < run.begin;
                                   });
        if (it == coarse_runs.begin())
            return std::nullopt;
        --it;
        if (global_index >= it->end)
            return std::nullopt;
        return it->group;
    }
    /** The group number of the cell, -1 when it is not coarsened. */
    int coarse_group_of(size_t global_index) const {
        const auto index = coarse_index_of(global_index);
        return index ? coarse_cells[*index].first : -1;
    }
    rd_coarse_cell_type *coarse_cell_of(size_t global_index) const {
        const auto index = coarse_index_of(global_index);
        return index ? coarse_cells[*index].second.get() : nullptr;
    }
    std::optional<size_t> host_cell_of(size_t global_index) const {
        if (host_cell.empty() || host_cell[global_index] == no_cell)
            return std::nullopt;
        return host_cell[global_index];
    }
};

/** A corner point grid as given by the GRDECL keywords COORD and ZCORN.

    Only the keywords are held; the corners of a cell are interpolated from
    the pillars when asked for. */
class GrdeclGrid : public Grid {
public:
    std::vector<float> coord;
    std::vector<float> zcorn;

    void get_cell_corners(size_t global_index,
                          CellCorners &corners) const override;
    std::pair<double, double> get_cell_z_range(size_t global_index, size_t i,
                                               size_t j,
                                               size_t k) const override;
    std::unique_ptr<rd::KW> alloc_coord_kw() const override;
};

/** A grid read from an EGRID file, which stores its geometry as a GRDECL grid. */
class EGrid : public GrdeclGrid {
public:
    EclipseData eclipse;
    EclipseData *eclipse_data() override { return &eclipse; }
    const EclipseData *eclipse_data() const override { return &eclipse; }
};

/** A grid read from a GRID file, which stores the eight corners of each cell
    as single precision floats. */
class GGrid : public Grid {
public:
    /** 24 floats per cell, x,y,z for each corner. Cells without geometry in the
        file have has_geometry == false. */
    std::vector<std::array<float, 24>> corners;
    std::vector<bool> has_geometry;
    EclipseData eclipse;

    EclipseData *eclipse_data() override { return &eclipse; }
    const EclipseData *eclipse_data() const override { return &eclipse; }
    bool cell_has_geometry(size_t global_index) const override {
        return has_geometry[global_index];
    }

    void get_cell_corners(size_t global_index,
                          CellCorners &corners) const override;
    std::pair<double, double> get_cell_z_range(size_t global_index, size_t i,
                                               size_t j,
                                               size_t k) const override;
};

/** A grid of identical parallelepipeds spanned by three vectors. */
class RegularGrid : public Grid {
public:
    bool cells_can_be_invalid() const override { return false; }
    std::array<double, 3> ivec{};
    std::array<double, 3> jvec{};
    std::array<double, 3> kvec{};
    EclipseData eclipse;

    EclipseData *eclipse_data() override { return &eclipse; }
    const EclipseData *eclipse_data() const override { return &eclipse; }

    void get_cell_corners(size_t global_index,
                          CellCorners &corners) const override;
};

} // namespace rd
