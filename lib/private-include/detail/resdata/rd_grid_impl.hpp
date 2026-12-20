#pragma once

#include <array>
#include <vector>

#include <resdata/rd_grid.hpp>

namespace rd {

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
class EGrid : public GrdeclGrid {};

/** A grid read from a GRID file, which stores the eight corners of each cell
    as single precision floats. */
class GGrid : public Grid {
public:
    /** 24 floats per cell, x,y,z for each corner. Cells without geometry in the
        file have has_geometry == false. */
    std::vector<std::array<float, 24>> corners;
    std::vector<bool> has_geometry;

    void get_cell_corners(size_t global_index,
                          CellCorners &corners) const override;
    std::pair<double, double> get_cell_z_range(size_t global_index, size_t i,
                                               size_t j,
                                               size_t k) const override;
};

/** A grid of identical parallelepipeds spanned by three vectors. */
class RegularGrid : public Grid {
public:
    std::array<double, 3> ivec{};
    std::array<double, 3> jvec{};
    std::array<double, 3> kvec{};

    void get_cell_corners(size_t global_index,
                          CellCorners &corners) const override;
};

} // namespace rd
