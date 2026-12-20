#pragma once

#include <cstdio>
#include <memory>
#include <filesystem>
#include <variant>
#include <array>
#include <optional>
#include <string>
#include <unordered_map>

#include <resdata/rd_coarse_cell.hpp>
#include <resdata/rd_kw.hpp>
#include <resdata/nnc_info.hpp>
#include <resdata/rd_util.hpp>
#include <vector>

#define RD_GRID_COORD_SIZE(nx, ny) (((nx) + 1) * ((ny) + 1) * 6)
#define RD_GRID_ZCORN_SIZE(nx, ny, nz) (((nx) * (ny) * (nz) * 8))

#define RD_GRID_GLOBAL_GRID "Global" // used as key in hash tables over grids.
#define RD_GRID_MAINGRID_LGR_NR 0

struct rd_cell_struct;
typedef struct rd_cell_struct rd_cell_type;
namespace rd {
class Grid;
}
typedef rd::Grid rd_grid_type;
void rd_grid_free(rd_grid_type *);
using rd_grid_ptr = std::unique_ptr<rd_grid_type, decltype(&rd_grid_free)>;

enum class OutsideGrid { above, below };

namespace rd {
/** A grid with cells given by their corner points, as in Eclipse style
    EGRID and GRID files. A main grid owns its LGRs (local grid refinements),
    and the LGRs refer back to the main grid through global_grid. */
class Grid {
public:
    Grid() = default;
    ~Grid();
    /** Copies would share the cell back references to the original grid. */
    Grid(const Grid &) = delete;
    Grid &operator=(const Grid &) = delete;

    size_t
        lgr_nr; /* EGRID files: corresponds to item 4 in gridhead - 0 for the main grid.
                   GRID files: 0 for the main grid, then 1 -> number of LGRs in
                               order read from file*/
    std::string name;  /* the name of the file for the main grid
                        - name of the lgr for lgrs. */
    size_t ny, nz, nx; /* validated non-negative in alloc_empty */
    size_t size;       /* == nx*ny*nz */
    size_t total_active;
    size_t total_active_fracture;
    std::vector<bool> visited; /* internal helper used when searching for index
                                 - empty when unused. */
    std::vector<std::optional<size_t>>
        index_map;                     /* this a list of nx*ny*nz elements,
                      where nullopt means inactive cell. */
    std::vector<size_t> inv_index_map; /* this is list of total_active elements
                                          - which point back to the index_map. */
    std::vector<std::optional<size_t>>
        fracture_index_map; /* For fractures: this a list of nx*ny*nz elements,
                               where nullopt means inactive cell .*/
    std::vector<size_t>
        inv_fracture_index_map; /* For fractures: this is list of total_active elements
                                   - which point back to the index_map. */
    std::vector<rd_cell_type> cells;

    std::optional<std::string>
        parent_name; /* the name of the parent for a nested lgr
                        - for the main grid, and also a lgr descending directly
                        from the main grid this will be nullopt. */
    std::unordered_map<std::string, rd_grid_type *> children;
    const rd_grid_type *parent_grid; /* the parent grid for this (lgr)
                                         - NULL for the main grid. */
    const rd_grid_type *global_grid; /* the global grid
                                        - NULL for the main grid. */

    bool coarsening_active;
    /** Group numbers are file supplied and may be sparse, so the groups are
        stored by number rather than in a vector indexed by number. */
    std::unordered_map<int, rd_coarse_cell_ptr> coarse_cells;
    /** the two fields below are for *storing* lgr grid instances. observe
        that these fields will be NULL for lgr grids, i.e. grids with
        lgr_nr > 0. */
    std::vector<rd_grid_ptr>
        LGR_list; /* a vector of rd_grid instances for LGRs. The index
                     corresponds to the order LGRs are read from file.
                     The vector is empty except for the main grid.*/
    std::vector<size_t>
        lgr_index_map; /* a vector that maps LGR-nr for EGRID files to index into the LGR_list.*/
    std::unordered_map<std::string, rd_grid_type *>
        LGR_hash; /* a hash of pointers to rd_grid instances - for name based lookup of lgr. */
    int parent_box[6]; /* integers i1,i2, j1,j2, k1,k2 of the parent grid region
                          containing this lgr. the indices are inclusive - zero offset */

    int dualp_flag;
    bool mapaxes_enabled;
    double unit_x[2];
    double unit_y[2];
    double origo[2];
    std::optional<std::array<float, 6>> mapaxes;
    std::unique_ptr<rd::KW> coord_kw{
        nullptr}; /* Retained for writing the grid to file.
                                    In principal it should be possible to
                                    recalculate this from the cell coordinates,
                                    but in cases with skewed cells this has proved
                                    numerically challenging. */

    UnitSystem unit_system;
    int eclipse_version;

    UnitSystem get_unit_system() const { return this->unit_system; }

    /** Only checks that i,j,k are in the required intervals:

        0 <= i < nx
        0 <= j < ny
        0 <= k < nz */
    bool ijk_valid(size_t i, size_t j, size_t k) const {
        return i < this->nx && j < this->ny && k < this->nz;
    }

    void get_dims(size_t *nx, size_t *ny, size_t *nz,
                  size_t *active_size) const {
        if (nx != NULL)
            *nx = this->nx;
        if (ny != NULL)
            *ny = this->ny;
        if (nz != NULL)
            *nz = this->nz;
        if (active_size != NULL)
            *active_size = this->total_active;
    }

    size_t get_nx() const { return this->nx; }

    size_t get_ny() const { return this->ny; }

    size_t get_nz() const { return this->nz; }

    size_t get_nactive() const { return this->total_active; }

    size_t get_nactive_fracture() const { return this->total_active_fracture; }

    /** This function returns the lgr_nr field of the grid; for GRID files, this
        is just the occurence number in the grid file. Starting with 0 at the main
        grid, and then increasing consecutively through the lgr sections.
        For EGRID files, this is the LGR number (fourth element in the
        gridhead). */
    size_t get_lgr_nr() const { return this->lgr_nr; }

    const char *get_name() const {
        return this->name.empty() ? NULL : this->name.c_str();
    }

    size_t get_global_size() const { return this->size; }

    size_t get_active_size() const { return this->get_nactive(); }

    bool use_mapaxes() const { return this->mapaxes_enabled; }

    size_t get_coord_size() const {
        return RD_GRID_COORD_SIZE(this->nx, this->ny);
    }

    size_t get_zcorn_size() const {
        return RD_GRID_ZCORN_SIZE(this->nx, this->ny, this->nz);
    }

    bool have_coarse_cells() const { return !this->coarse_cells.empty(); }

    size_t get_num_coarse_groups() const { return this->coarse_cells.size(); }

    bool cell_in_coarse_group1(size_t global_index) const;

    rd_coarse_cell_type *iget_coarse_group(int coarse_nr) const;

    /** Returns a vector with values from rd_kw from the column given by (i,j).
        If @rd_kw has size nactive the inactive k values will not be set and the
        value be nan.

        The column vector will be filled with double values, the content of
        rd_kw will be converted to double in the case INTE, REAL and DOUB
        types, otherwise it raises std::invalid_argument. */
    std::vector<double> get_column_property(const rd::KW *rd_kw, size_t i,
                                            size_t j) const;

    /** This function will return (by reference) the x,y,z values of corner
        nr 'corner_nr' in cell 'global_index'. See the documentation of
        tetraheder decomposition for the numbering of the corners. */
    void get_cell_corner_xyz1(size_t global_index, int corner_nr, double *xpos,
                              double *ypos, double *zpos) const;

    void get_corner_xyz(size_t i, size_t j, size_t k, double *xpos,
                        double *ypos, double *zpos) const;

    double get_cell_dx1(size_t global_index) const;

    /** The current algorithm for calculating the cell dimensions DX,DY and DZ
        reproduces the Eclipse results from the INIT file quite well, relative error
        on the order 1e-4 for DX and DY and 1e-3 for DZ.

        Observe that the DX, DY and DZ values are not tied to the cell volume; i.e.
        the relationship:

        DX * DY * DZ = V

        does generally not hold. */
    double get_cell_dy1(size_t global_index) const;

    double get_cell_dz1(size_t global_index) const;

    double get_cell_thickness1(size_t global_index) const;

    void get_distance(size_t global_index1, size_t global_index2, double *dx,
                      double *dy, double *dz);

    double get_cdepth1(size_t global_index);

    bool cell_contains_xyz1(size_t global_index, double x, double y,
                            double z) const;

    double get_cell_volume1(size_t global_index) const;

    double get_cell_volume1A(size_t active_index) const;

    /** This function will find the global index of the cell containing the
        world coordinates (x,y,z), if no cell can be found the function
        will return -1.

        The function is basically based on scanning through the cells in
        natural (i fastest) order and querying whether the cell[i,j,k]
        contains the (x,y,z) point; not very elegant :-(

        The last argument - 'start_index' - can be used to speed things up
        a bit if you have reasonable guess of where the the (x,y,z) is
        located. The start_index value is used as this:


        start_index == 0: I do not have a clue, start from the beginning
        and scan through the grid linearly.


        start_index != 0:
        1. Check the cell 'start_index'.
        2. Check the neighbours (i +/- 1, j +/- 1, k +/- 1 ).
        3. Give up and do a linear search starting from start_index. */
    std::optional<size_t>
    get_global_index_from_xyz(double x, double y, double z,
                              std::optional<size_t> start_index = std::nullopt);

    bool get_ij_from_xy(double x, double y, size_t k, size_t *i,
                        size_t *j) const;

    /** Converts: (i,j,k) -> active_index
        (i,j,k ) are zero offset.

        Returns nullopt if the cell is not active. */
    std::optional<size_t> get_active_index3(size_t i, size_t j, size_t k) const;

    /** Converts: global_index -> active_index.

        Returns nullopt if the cell is not active. */
    std::optional<size_t> get_active_index1(size_t global_index) const;

    /** Converts: global_index -> active_fracture_index.

        Returns nullopt if the cell is not an active fracture cell. */
    std::optional<size_t> get_active_fracture_index1(size_t global_index) const;

    bool cell_active3(size_t i, size_t j, size_t k) const;

    bool cell_active1(size_t global_index) const;

    /** Converts: (i,j,k) -> global_index. i,j,k are zero offset. */
    size_t get_global_index3(size_t i, size_t j, size_t k) const;

    /** Converts: active_index -> global_index */
    size_t get_global_index1A(size_t active_index) const;

    /** Converts: active_fracture_index -> global_index.

        Returns nullopt if the grid has no fracture cells, or if
        active_fracture_index is out of range. */
    std::optional<size_t>
    get_global_index1F(size_t active_fracture_index) const;

    const nnc_info_type *get_cell_nnc_info1(size_t global_index) const;

    /** The function rd_grid_add_self_nnc() will add a NNC connection
        between two cells in the same grid. Observe that there are two
        peculiarities with this implementation:

        1. In the rd_grid structure the nnc information is distributed
        among the cells. The main purpose of adding the nnc information
        like this is to include the NNC information in the EGRID files
        when writing to disk. Before being written to disk the NNC
        information is serialized into vectors NNC1 and NNC2. It is the
        ordering in the NNC1 and NNC2 vectors which must be correct, and
        that is goverened by the nnc_index argument - i.e. the nnc_index
        serves as an 'ID' for the NNC connections.

        After all NCC information has been entered you should be certain
        that all nnc_index values in the range [0,num_nnc] have been
        set.


        2. To get valid NNC information to load in e.g. Resinsight the
        corresponding TRANNNC keyword must be added to the INIT file,
        i.e. the calling scope must create a rd_kw with
        transmissibility values in parallell with adding NNC information
        to the grid:

        ERT::FortIO init_file("CASE.INIT", std::ios_base::out, ...
        rd_grid_type * grid ...
        rd::KW trannnc_kw{"TRANNNC" , num_nnc , RD_FLOAT_TYPE};

        for (int i = 0; i < num_nnc; i++) {
        int   g1 = ...
        int   g2 = ..
        float T  = ..

        rd_grid_add_self_nnc( grid , g1 , g2 , i );
        trannnc_kw.at<float>( i ) = T;
        }
        ...
        rd_grid_fwrite_EGRID( grid , ... );
        trannnc_kw.fwrite(init_file ); */
    void add_self_nnc(size_t cell_index1, size_t cell_index2, size_t nnc_index);

    std::unique_ptr<rd::KW> alloc_volume_kw(bool active_size) const;

    std::optional<std::unique_ptr<rd::KW>> alloc_mapaxes_kw() const;

    std::unique_ptr<rd::KW> alloc_coord_kw() const;

    /** Converts global_index -> (i,j,k)

        This function returns C-based zero offset indices. cell_ */
    void get_ijk1(size_t global_index, size_t *i, size_t *j, size_t *k) const;

    void get_xyz3(size_t i, size_t j, size_t k, double *xpos, double *ypos,
                  double *zpos);

    /** Functions to get the 'true' (i.e. UTM or whatever) position (x,y,z).

        The cell center is calculated as the plain average of the eight
        corner positions, it is quite simple to construct cells where this
        average position is on the outside of the cell - hence there is no
        guarantee that the (x,y,z) position returned from this function
        actually is on the inside of the cell. */
    void get_xyz1(size_t global_index, double *xpos, double *ypos,
                  double *zpos);

    bool compare(rd_grid_type *g2, bool include_lgr, bool include_nnc,
                 bool verbose);

    double get_top1A(size_t active_index) const;

    double get_top2(size_t i, size_t j) const;

    double get_bottom2(size_t i, size_t j) const;

    /** Returns OutsideGrid if depth is above the top or below the bottom of the column */
    std::variant<OutsideGrid, size_t> locate_depth(double depth, size_t i,
                                                   size_t j) const;

    bool cell_invalid1(size_t global_index) const;

    bool cell_valid1(size_t global_index) const;

    /** The following functions will return the LGR subgrid referenced by
        the coordinates given. Observe the following:

        1. The functions will happily return NULL if no LGR is associated
        with the cell indicated - in fact that is (currently) the only
        way to query whether a particular cell has a LGR.

        2. If a certain cell is refined in several levels this function
        will return a pointer to the first level of refinement. The
        return value can can be used for repeated calls to descend
        deeper into the refinement hierarchy. */
    const rd_grid_type *get_cell_lgr1(size_t global_index) const;

    /** Return the number of LGR's associated with this main grid
        instance. The main grid is not counted. */
    size_t get_num_lgr() const;

    /** The lgr_index has zero offset
        rd_grid_iget_lgr( rd_grid , 0); will return the first lgr
        rd_grid_iget_lgr( rd_grid , 1); will return the second lgr
        The method throws std::out_of_range if lgr_index is out of bounds. */
    rd_grid_type *iget_lgr(size_t lgr_index) const;

    /** This function returns the lgr with the given lgr_nr. The lgr_nr is
        the fourth element in the GRIDHEAD for EGRID files.  The lgr nr is
        equal to the grid nr if the grid's are consecutive numbered and
        read from file in increasing lgr nr order.

        This method can only be used for EGRID files. For GRID files the
        lgr_nr is 0 for all grids. */
    rd_grid_type *get_lgr_from_lgr_nr(size_t lgr_nr) const;

    /** This functon will return a a rd_grid instance corresponding to the
        lgr with name lgr_name. The function throws std::out_of_range if no
        lgr with this name is installed under the present main grid; check
        first with rd_grid_has_lgr() if in doubt.

        Leading/trailing spaces on lgr_name are stripped prior to the hash lookup. */
    rd_grid_type *get_lgr(const char *__lgr_name) const;

    /** Returns true/false if the main grid has a a lgr with name
        __lgr_name. Leading/trailing spaces are stripped before checking. */
    bool has_lgr(const char *__lgr_name) const;

    bool has_lgr_nr(size_t lgr_nr) const;

    const char *iget_lgr_name(size_t lgr_index) const;

    const char *get_lgr_name(size_t lgr_nr) const;

    double get_property(const rd::KW *rd_kw, size_t i, size_t j,
                        size_t k) const;

    bool test_lgr_consistency() const;

    /** The construction with rd_grid_fwrite_EGRID() and
        rd_grid_fwrite_EGRID2() is an attempt to create API stability. New
        code should use the rd_grid_fwrite_EGRID2() function. */
    void fwrite_EGRID(const char *filename, bool output_metric);

    void fwrite_EGRID2(const char *filename, UnitSystem output_unit);

    void fwrite_GRID2(const char *filename, UnitSystem output_unit) const;

    std::unique_ptr<rd::KW> alloc_zcorn_kw() const;

    std::unique_ptr<rd::KW> alloc_actnum_kw() const;

    bool dual_grid() const;

    bool cell_regular1(size_t global_index);

    void init_zcorn_data(float *zcorn) const;

    void init_coord_data(float *coord) const;

    void init_actnum_data(int *actnum) const;

    void compressed_kw_copy(rd::KW *target_kw, const rd::KW *src_kw) const;

    void global_kw_copy(rd::KW *target_kw, const rd::KW *src_kw) const;

    void export_cell_corners1(size_t global_index, double *x, double *y,
                              double *z) const;

    /** This function is meant to be used w/ pandas datafram and numpy
        Note: global_index must be allocated w/ rd_grid->total_active or rd_grid->global_size int32 data points
             index_data must be allocated w/ (4 * rd_grid->total_active or rd_grid->global_size) int32 data points. */
    void export_index(int *global_index, int *index_data,
                      bool active_only) const;

    float output_scaling(UnitSystem output_unit) const;
};
} // namespace rd

inline bool rd_grid_have_coarse_cells(const rd_grid_type *main_grid) {
    return main_grid->have_coarse_cells();
}
inline bool rd_grid_cell_in_coarse_group1(const rd_grid_type *main_grid,
                                          size_t global_index) {
    return main_grid->cell_in_coarse_group1(global_index);
}
inline size_t rd_grid_get_num_coarse_groups(const rd_grid_type *main_grid) {
    return main_grid->get_num_coarse_groups();
}
inline rd_coarse_cell_type *
rd_grid_iget_coarse_group(const rd_grid_type *rd_grid, int coarse_nr) {
    return rd_grid->iget_coarse_group(coarse_nr);
}
inline std::vector<double>
rd_grid_get_column_property(const rd_grid_type *rd_grid, const rd::KW *rd_kw,
                            size_t i, size_t j) {
    return rd_grid->get_column_property(rd_kw, i, j);
}
inline void rd_grid_get_cell_corner_xyz1(const rd_grid_type *grid,
                                         size_t global_index, int corner_nr,
                                         double *xpos, double *ypos,
                                         double *zpos) {
    grid->get_cell_corner_xyz1(global_index, corner_nr, xpos, ypos, zpos);
}
inline void rd_grid_get_corner_xyz(const rd_grid_type *grid, size_t i, size_t j,
                                   size_t k, double *xpos, double *ypos,
                                   double *zpos) {
    grid->get_corner_xyz(i, j, k, xpos, ypos, zpos);
}

inline double rd_grid_get_cell_dx1(const rd_grid_type *grid,
                                   size_t global_index) {
    return grid->get_cell_dx1(global_index);
}
inline double rd_grid_get_cell_dy1(const rd_grid_type *grid,
                                   size_t global_index) {
    return grid->get_cell_dy1(global_index);
}
inline double rd_grid_get_cell_dz1(const rd_grid_type *grid,
                                   size_t global_index) {
    return grid->get_cell_dz1(global_index);
}
inline double rd_grid_get_cell_thickness1(const rd_grid_type *grid,
                                          size_t global_index) {
    return grid->get_cell_thickness1(global_index);
}

inline void rd_grid_get_distance(rd_grid_type *grid, size_t global_index1,
                                 size_t global_index2, double *dx, double *dy,
                                 double *dz) {
    grid->get_distance(global_index1, global_index2, dx, dy, dz);
}
inline double rd_grid_get_cdepth1(rd_grid_type *grid, size_t global_index) {
    return grid->get_cdepth1(global_index);
}
inline bool rd_grid_cell_contains_xyz1(const rd_grid_type *rd_grid,
                                       size_t global_index, double x, double y,
                                       double z) {
    return rd_grid->cell_contains_xyz1(global_index, x, y, z);
}
inline double rd_grid_get_cell_volume1(const rd_grid_type *rd_grid,
                                       size_t global_index) {
    return rd_grid->get_cell_volume1(global_index);
}
inline double rd_grid_get_cell_volume1A(const rd_grid_type *rd_grid,
                                        size_t active_index) {
    return rd_grid->get_cell_volume1A(active_index);
}
inline std::optional<size_t> rd_grid_get_global_index_from_xyz(
    rd_grid_type *grid, double x, double y, double z,
    std::optional<size_t> start_index = std::nullopt) {
    return grid->get_global_index_from_xyz(x, y, z, start_index);
}
inline bool rd_grid_get_ij_from_xy(const rd_grid_type *grid, double x, double y,
                                   size_t k, size_t *i, size_t *j) {
    return grid->get_ij_from_xy(x, y, k, i, j);
}
inline const char *rd_grid_get_name(const rd_grid_type *rd_grid) {
    return rd_grid->get_name();
}
inline std::optional<size_t>
rd_grid_get_active_index3(const rd_grid_type *rd_grid, size_t i, size_t j,
                          size_t k) {
    return rd_grid->get_active_index3(i, j, k);
}
inline std::optional<size_t>
rd_grid_get_active_index1(const rd_grid_type *rd_grid, size_t global_index) {
    return rd_grid->get_active_index1(global_index);
}
inline std::optional<size_t>
rd_grid_get_active_fracture_index1(const rd_grid_type *rd_grid,
                                   size_t global_index) {
    return rd_grid->get_active_fracture_index1(global_index);
}
inline bool rd_grid_cell_active3(const rd_grid_type *rd_grid, size_t i,
                                 size_t j, size_t k) {
    return rd_grid->cell_active3(i, j, k);
}
inline bool rd_grid_cell_active1(const rd_grid_type *rd_grid,
                                 size_t global_index) {
    return rd_grid->cell_active1(global_index);
}
inline bool rd_grid_ijk_valid(const rd_grid_type *grid, size_t i, size_t j,
                              size_t k) {
    return grid->ijk_valid(i, j, k);
}
inline size_t rd_grid_get_global_index3(const rd_grid_type *rd_grid, size_t i,
                                        size_t j, size_t k) {
    return rd_grid->get_global_index3(i, j, k);
}
inline size_t rd_grid_get_global_index1A(const rd_grid_type *rd_grid,
                                         size_t active_index) {
    return rd_grid->get_global_index1A(active_index);
}
inline std::optional<size_t>
rd_grid_get_global_index1F(const rd_grid_type *rd_grid,
                           size_t active_fracture_index) {
    return rd_grid->get_global_index1F(active_fracture_index);
}

inline const nnc_info_type *rd_grid_get_cell_nnc_info1(const rd_grid_type *grid,
                                                       size_t global_index) {
    return grid->get_cell_nnc_info1(global_index);
}
inline void rd_grid_add_self_nnc(rd_grid_type *grid, size_t cell_index1,
                                 size_t cell_index2, size_t nnc_index) {
    grid->add_self_nnc(cell_index1, cell_index2, nnc_index);
}
rd_grid_type *rd_grid_alloc_GRDECL_kw(size_t nx, size_t ny, size_t nz,
                                      const rd::KW *zcorn_kw,
                                      const rd::KW *coord_kw,
                                      const rd::KW *actnum_kw,
                                      const rd::KW *mapaxes_kw);
rd_grid_type *rd_grid_alloc(const char *);
rd_grid_type *rd_grid_load_case(const char *case_input,
                                bool apply_mapaxes = true);
rd_grid_type *rd_grid_alloc_rectangular(size_t nx, size_t ny, size_t nz,
                                        double dx, double dy, double dz,
                                        const int *actnum);
inline std::unique_ptr<rd::KW> rd_grid_alloc_volume_kw(const rd_grid_type *grid,
                                                       bool active_size) {
    return grid->alloc_volume_kw(active_size);
}
inline std::optional<std::unique_ptr<rd::KW>>
rd_grid_alloc_mapaxes_kw(const rd_grid_type *grid) {
    return grid->alloc_mapaxes_kw();
}
inline std::unique_ptr<rd::KW>
rd_grid_alloc_coord_kw(const rd_grid_type *grid) {
    return grid->alloc_coord_kw();
}

void rd_grid_free(rd_grid_type *);
inline void rd_grid_get_dims(const rd_grid_type *grid, size_t *nx, size_t *ny,
                             size_t *nz, size_t *active_size) {
    grid->get_dims(nx, ny, nz, active_size);
}
inline size_t rd_grid_get_nz(const rd_grid_type *grid) {
    return grid->get_nz();
}
inline size_t rd_grid_get_nx(const rd_grid_type *grid) {
    return grid->get_nx();
}
inline size_t rd_grid_get_ny(const rd_grid_type *grid) {
    return grid->get_ny();
}
inline size_t rd_grid_get_nactive(const rd_grid_type *grid) {
    return grid->get_nactive();
}
inline size_t rd_grid_get_nactive_fracture(const rd_grid_type *grid) {
    return grid->get_nactive_fracture();
}
inline void rd_grid_get_ijk1(const rd_grid_type *grid, size_t global_index,
                             size_t *i, size_t *j, size_t *k) {
    grid->get_ijk1(global_index, i, j, k);
}
inline void rd_grid_get_xyz3(rd_grid_type *grid, size_t i, size_t j, size_t k,
                             double *xpos, double *ypos, double *zpos) {
    grid->get_xyz3(i, j, k, xpos, ypos, zpos);
}
inline void rd_grid_get_xyz1(rd_grid_type *grid, size_t global_index,
                             double *xpos, double *ypos, double *zpos) {
    grid->get_xyz1(global_index, xpos, ypos, zpos);
}

inline size_t rd_grid_get_global_size(const rd_grid_type *rd_grid) {
    return rd_grid->get_global_size();
}
inline bool rd_grid_compare(rd_grid_type *g1, rd_grid_type *g2,
                            bool include_lgr, bool include_nnc, bool verbose) {
    return g1->compare(g2, include_lgr, include_nnc, verbose);
}
inline size_t rd_grid_get_active_size(const rd_grid_type *rd_grid) {
    return rd_grid->get_active_size();
}

inline double rd_grid_get_top1A(const rd_grid_type *grid, size_t active_index) {
    return grid->get_top1A(active_index);
}
inline double rd_grid_get_top2(const rd_grid_type *grid, size_t i, size_t j) {
    return grid->get_top2(i, j);
}
inline double rd_grid_get_bottom2(const rd_grid_type *grid, size_t i,
                                  size_t j) {
    return grid->get_bottom2(i, j);
}
inline std::variant<OutsideGrid, size_t>
rd_grid_locate_depth(const rd_grid_type *grid, double depth, size_t i,
                     size_t j) {
    return grid->locate_depth(depth, i, j);
}

inline bool rd_grid_cell_invalid1(const rd_grid_type *rd_grid,
                                  size_t global_index) {
    return rd_grid->cell_invalid1(global_index);
}

inline bool rd_grid_cell_valid1(const rd_grid_type *rd_grid,
                                size_t global_index) {
    return rd_grid->cell_valid1(global_index);
}

/** lgr related functions */
inline const rd_grid_type *rd_grid_get_cell_lgr1(const rd_grid_type *grid,
                                                 size_t global_index) {
    return grid->get_cell_lgr1(global_index);
}
inline size_t rd_grid_get_num_lgr(const rd_grid_type *main_grid) {
    return main_grid->get_num_lgr();
}
inline size_t rd_grid_get_lgr_nr(const rd_grid_type *rd_grid) {
    return rd_grid->get_lgr_nr();
}
inline rd_grid_type *rd_grid_iget_lgr(const rd_grid_type *main_grid,
                                      size_t lgr_index) {
    return main_grid->iget_lgr(lgr_index);
}
inline rd_grid_type *rd_grid_get_lgr_from_lgr_nr(const rd_grid_type *main_grid,
                                                 size_t lgr_nr) {
    return main_grid->get_lgr_from_lgr_nr(lgr_nr);
}
inline rd_grid_type *rd_grid_get_lgr(const rd_grid_type *main_grid,
                                     const char *__lgr_name) {
    return main_grid->get_lgr(__lgr_name);
}
inline bool rd_grid_has_lgr(const rd_grid_type *main_grid,
                            const char *__lgr_name) {
    return main_grid->has_lgr(__lgr_name);
}
inline bool rd_grid_has_lgr_nr(const rd_grid_type *main_grid, size_t lgr_nr) {
    return main_grid->has_lgr_nr(lgr_nr);
}
inline const char *rd_grid_iget_lgr_name(const rd_grid_type *rd_grid,
                                         size_t lgr_index) {
    return rd_grid->iget_lgr_name(lgr_index);
}
inline const char *rd_grid_get_lgr_name(const rd_grid_type *rd_grid,
                                        size_t lgr_nr) {
    return rd_grid->get_lgr_name(lgr_nr);
}

inline double rd_grid_get_property(const rd_grid_type *rd_grid,
                                   const rd::KW *rd_kw, size_t i, size_t j,
                                   size_t k) {
    return rd_grid->get_property(rd_kw, i, j, k);
}
inline bool rd_grid_test_lgr_consistency(const rd_grid_type *rd_grid) {
    return rd_grid->test_lgr_consistency();
}

inline void rd_grid_fwrite_EGRID(rd_grid_type *grid, const char *filename,
                                 bool output_metric) {
    grid->fwrite_EGRID(filename, output_metric);
}
inline void rd_grid_fwrite_EGRID2(rd_grid_type *grid, const char *filename,
                                  UnitSystem output_unit) {
    grid->fwrite_EGRID2(filename, output_unit);
}

inline void rd_grid_fwrite_GRID2(const rd_grid_type *grid, const char *filename,
                                 UnitSystem output_unit) {
    grid->fwrite_GRID2(filename, output_unit);
}

inline std::unique_ptr<rd::KW>
rd_grid_alloc_zcorn_kw(const rd_grid_type *grid) {
    return grid->alloc_zcorn_kw();
}
inline std::unique_ptr<rd::KW>
rd_grid_alloc_actnum_kw(const rd_grid_type *grid) {
    return grid->alloc_actnum_kw();
}
inline bool rd_grid_dual_grid(const rd_grid_type *rd_grid) {
    return rd_grid->dual_grid();
}

inline bool rd_grid_cell_regular1(rd_grid_type *rd_grid, size_t global_index) {
    return rd_grid->cell_regular1(global_index);
}
inline void rd_grid_init_zcorn_data(const rd_grid_type *grid, float *zcorn) {
    grid->init_zcorn_data(zcorn);
}
inline size_t rd_grid_get_zcorn_size(const rd_grid_type *grid) {
    return grid->get_zcorn_size();
}

inline void rd_grid_init_coord_data(const rd_grid_type *grid, float *coord) {
    grid->init_coord_data(coord);
}
inline size_t rd_grid_get_coord_size(const rd_grid_type *grid) {
    return grid->get_coord_size();
}

inline void rd_grid_init_actnum_data(const rd_grid_type *grid, int *actnum) {
    grid->init_actnum_data(actnum);
}
inline bool rd_grid_use_mapaxes(const rd_grid_type *grid) {
    return grid->use_mapaxes();
}
inline void rd_grid_compressed_kw_copy(const rd_grid_type *grid,
                                       rd::KW *target_kw,
                                       const rd::KW *src_kw) {
    grid->compressed_kw_copy(target_kw, src_kw);
}
inline void rd_grid_global_kw_copy(const rd_grid_type *grid, rd::KW *target_kw,
                                   const rd::KW *src_kw) {
    grid->global_kw_copy(target_kw, src_kw);
}
inline void rd_grid_export_cell_corners1(const rd_grid_type *grid,
                                         size_t global_index, double *x,
                                         double *y, double *z) {
    grid->export_cell_corners1(global_index, x, y, z);
}

inline UnitSystem rd_grid_get_unit_system(const rd_grid_type *grid) {
    return grid->get_unit_system();
}
inline void rd_grid_export_index(const rd_grid_type *grid, int *global_index,
                                 int *index_data, bool active_only) {
    grid->export_index(global_index, index_data, active_only);
}
inline float rd_grid_output_scaling(const rd_grid_type *grid,
                                    UnitSystem output_unit) {
    return grid->output_scaling(output_unit);
}

rd_grid_ptr make_rectangular_grid(size_t nx, size_t ny, size_t nz, double dx,
                                  double dy, double dz, const int *actnum);
rd_grid_ptr read_grid(const std::filesystem::path &filename);
