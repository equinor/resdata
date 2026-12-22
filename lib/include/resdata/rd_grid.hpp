#pragma once

#include <cstdio>
#include <memory>
#include <filesystem>
#include <variant>
#include <array>
#include <tuple>
#include <utility>
#include <optional>
#include <string>
#include <unordered_map>

#include <ert/geometry/geo_polygon.hpp>
#include <resdata/FortIO.hpp>
#include <resdata/rd_coarse_cell.hpp>
#include <resdata/rd_file.hpp>
#include <resdata/rd_kw.hpp>
#include <resdata/rd_kw_magic.hpp>
#include <resdata/nnc_info.hpp>
#include <resdata/rd_util.hpp>
#include <vector>

#define RD_GRID_COORD_SIZE(nx, ny) (((nx) + 1) * ((ny) + 1) * 6)
#define RD_GRID_ZCORN_SIZE(nx, ny, nz) (((nx) * (ny) * (nz) * 8))

#define RD_GRID_GLOBAL_GRID "Global" // used as key in hash tables over grids.
#define RD_GRID_MAINGRID_LGR_NR 0

namespace rd {
struct Cell;
struct Point;
class Grid;
} // namespace rd
using rd_grid_ptr = std::unique_ptr<rd::Grid>;

enum class OutsideGrid { above, below };

namespace rd {
/** A grid with cells given by their corner points, as in Eclipse style
    EGRID and GRID files. A main grid owns its LGRs (local grid refinements),
    and the LGRs refer back to the main grid through global_grid. */
class Grid {
public:
    Grid(const Grid *global_grid, UnitSystem unit_system, int dualp_flag,
         size_t nx, size_t ny, size_t nz, size_t lgr_nr, bool init_valid);
    ~Grid();
    /** Copies would share the cell back references to the original grid. */
    Grid(const Grid &) = delete;
    Grid &operator=(const Grid &) = delete;

    UnitSystem get_unit_system() const { return this->unit_system; }

    /** Only checks that i,j,k are in the required intervals:

        0 <= i < nx
        0 <= j < ny
        0 <= k < nz */
    bool ijk_valid(size_t i, size_t j, size_t k) const {
        return i < this->nx && j < this->ny && k < this->nz;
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
        return this->name.empty() ? nullptr : this->name.c_str();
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

    std::optional<size_t> get_host_cell(size_t global_index) const {
        if (global_index < this->hostnum.size() &&
            this->hostnum[global_index] > 0)
            return static_cast<size_t>(this->hostnum[global_index] - 1);
        return std::nullopt;
    }

    std::optional<int> get_coarse_group(size_t global_index) const {
        if (global_index < this->corsnum.size() &&
            this->corsnum[global_index] > 0)
            return this->corsnum[global_index] - 1;
        return std::nullopt;
    }

    bool have_coarse_cells() const { return !this->coarse_cells.empty(); }

    size_t get_num_coarse_groups() const { return this->coarse_cells.size(); }

    bool cell_in_coarse_group1(size_t global_index) const;

    rd::CoarseCell *iget_coarse_group(int coarse_nr) const;

    /** Returns a vector with values from rd_kw from the column given by (i,j).
        If @rd_kw has size nactive the inactive k values will not be set and the
        value be nan.

        The column vector will be filled with double values, the content of
        rd_kw will be converted to double in the case INTE, REAL and DOUB
        types, otherwise it raises std::invalid_argument. */
    std::vector<double> get_column_property(const rd::KW *rd_kw, size_t i,
                                            size_t j) const;

    /** Returns the x,y,z values of corner nr 'corner_nr' in cell
        'global_index'. See the documentation of tetraheder decomposition for
        the numbering of the corners. Throws std::out_of_range if corner_nr
        is not in [0,7]. */
    std::tuple<double, double, double>
    get_cell_corner_xyz1(size_t global_index, int corner_nr) const;

    std::tuple<double, double, double> get_corner_xyz(size_t i, size_t j,
                                                      size_t k) const;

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

    double get_cell_thickness1(size_t global_index) const {
        return this->get_cell_dz1(global_index);
    }

    void get_distance(size_t global_index1, size_t global_index2, double *dx,
                      double *dy, double *dz) const;

    double get_cdepth1(size_t global_index) const;

    bool cell_contains_xyz1(size_t global_index, double x, double y,
                            double z) const;

    double get_cell_volume1(size_t global_index) const;

    double get_cell_volume1A(size_t active_index) const {
        return this->get_cell_volume1(this->get_global_index1A(active_index));
    }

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
    std::optional<size_t> get_global_index_from_xyz(
        double x, double y, double z,
        std::optional<size_t> start_index = std::nullopt) const;

    /** Returns (i,j) of the cell in layer k containing (x,y), or nullopt if
        the point is outside the layer. */
    std::optional<std::tuple<size_t, size_t>> get_ij_from_xy(double x, double y,
                                                             size_t k) const;

    /** Converts: (i,j,k) -> active_index
        (i,j,k ) are zero offset.

        Returns nullopt if the cell is not active. */
    std::optional<size_t> get_active_index3(size_t i, size_t j,
                                            size_t k) const {
        return this->get_active_index1(this->get_global_index3(i, j, k));
    }

    /** Converts: global_index -> active_index.

        Returns nullopt if the cell is not active. */
    std::optional<size_t> get_active_index1(size_t global_index) const {
        return this->index_map.at(global_index);
    }

    /** Converts: global_index -> active_fracture_index.

        Returns nullopt if the cell is not an active fracture cell. */
    std::optional<size_t>
    get_active_fracture_index1(size_t global_index) const {
        return this->fracture_index_map.empty()
                   ? std::nullopt
                   : this->fracture_index_map.at(global_index);
    }

    bool cell_active3(size_t i, size_t j, size_t k) const {
        return this->cell_active1(this->get_global_index3(i, j, k));
    }

    bool cell_active1(size_t global_index) const {
        return this->index_map.at(global_index).has_value();
    }

    /** Converts: (i,j,k) -> global_index. i,j,k are zero offset. */
    size_t get_global_index3(size_t i, size_t j, size_t k) const;

    /** Converts: active_index -> global_index */
    size_t get_global_index1A(size_t active_index) const {
        return this->inv_index_map.at(active_index);
    }

    /** Converts: active_fracture_index -> global_index.

        Returns nullopt if the grid has no fracture cells, or if
        active_fracture_index is out of range. */
    std::optional<size_t>
    get_global_index1F(size_t active_fracture_index) const;

    rd::NNCInfo *get_cell_nnc_info1(size_t global_index) const;

    /** The method add_self_nnc() will add a NNC connection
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
        rd::Grid * grid ...
        rd::KW trannnc_kw{"TRANNNC" , num_nnc , RD_FLOAT_TYPE};

        for (int i = 0; i < num_nnc; i++) {
        int   g1 = ...
        int   g2 = ..
        float T  = ..

        grid->add_self_nnc( g1 , g2 , i );
        trannnc_kw.at<float>( i ) = T;
        }
        ...
        grid->fwrite_EGRID( ... );
        trannnc_kw.fwrite(init_file ); */
    void add_self_nnc(size_t cell_index1, size_t cell_index2, size_t nnc_index);

    /** Adds the directed non-neighbour connection from the cell with global
        index cell_index in this grid to cell other_cell_index in the grid
        with number other_lgr_nr. Throws std::out_of_range if cell_index is
        not a cell. */
    void add_nnc(size_t cell_index, size_t other_lgr_nr,
                 size_t other_cell_index, size_t nnc_index);

    std::unique_ptr<rd::KW> alloc_volume_kw(bool active_size) const;

    std::optional<std::unique_ptr<rd::KW>> alloc_mapaxes_kw() const;

    std::unique_ptr<rd::KW> alloc_coord_kw() const;

    /** Converts global_index -> (i,j,k)

        This function returns C-based zero offset indices. cell_ */
    std::tuple<size_t, size_t, size_t> get_ijk1(size_t global_index) const;

    std::tuple<double, double, double> get_xyz3(size_t i, size_t j,
                                                size_t k) const;

    /** Functions to get the 'true' (i.e. UTM or whatever) position (x,y,z).

        The cell center is calculated as the plain average of the eight
        corner positions, it is quite simple to construct cells where this
        average position is on the outside of the cell - hence there is no
        guarantee that the (x,y,z) position returned from this function
        actually is on the inside of the cell. */
    std::tuple<double, double, double> get_xyz1(size_t global_index) const;

    bool compare(rd::Grid *g2, bool include_lgr, bool include_nnc,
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
    const rd::Grid *get_cell_lgr1(size_t global_index) const;

    /** Return the number of LGR's associated with this main grid
        instance. The main grid is not counted. */
    size_t get_num_lgr() const {
        this->assert_main_grid();
        return this->LGR_list.size();
    }

    /** The lgr_index has zero offset
        iget_lgr(0) will return the first lgr
        iget_lgr(1) will return the second lgr
        The method throws std::out_of_range if lgr_index is out of bounds. */
    rd::Grid *iget_lgr(size_t lgr_index) const {
        this->assert_main_grid();
        return this->LGR_list.at(lgr_index).get();
    }

    /** This function returns the lgr with the given lgr_nr. The lgr_nr is
        the fourth element in the GRIDHEAD for EGRID files.  The lgr nr is
        equal to the grid nr if the grid's are consecutive numbered and
        read from file in increasing lgr nr order.

        This method can only be used for EGRID files. For GRID files the
        lgr_nr is 0 for all grids. */
    rd::Grid *get_lgr_from_lgr_nr(size_t lgr_nr) const {
        this->assert_main_grid();
        return this->LGR_list.at(this->lgr_index_map.at(lgr_nr)).get();
    }

    /** This functon will return a a rd_grid instance corresponding to the
        lgr with name lgr_name. The function throws std::out_of_range if no
        lgr with this name is installed under the present main grid; check
        first with has_lgr() if in doubt.

        Leading/trailing spaces on lgr_name are stripped prior to the hash lookup. */
    rd::Grid *get_lgr(const std::string &lgr_name) const {
        this->assert_main_grid();
        return this->LGR_hash.at(rd::strip_spaces(lgr_name));
    }

    /** Returns true/false if the main grid has a a lgr with name
        lgr_name. Leading/trailing spaces are stripped before checking. */
    bool has_lgr(const std::string &lgr_name) const {
        this->assert_main_grid();
        return this->LGR_hash.count(rd::strip_spaces(lgr_name)) > 0;
    }

    bool has_lgr_nr(size_t lgr_nr) const {
        this->assert_main_grid();
        return this->lgr_index_map.size() > lgr_nr;
    }

    const char *iget_lgr_name(size_t lgr_index) const;

    const char *get_lgr_name(size_t lgr_nr) const;

    double get_property(const rd::KW *rd_kw, size_t i, size_t j,
                        size_t k) const;

    bool test_lgr_consistency() const;

    void fwrite_EGRID(const char *filename, UnitSystem output_unit);

    void fwrite_GRID2(const char *filename, UnitSystem output_unit) const;

    std::unique_ptr<rd::KW> alloc_zcorn_kw() const;

    std::unique_ptr<rd::KW> alloc_actnum_kw() const;

    /** The HOSTNUM keyword of an lgr, or nullptr if no cell has a host cell.
        */
    std::unique_ptr<rd::KW> alloc_hostnum_kw() const;

    /** The CORSNUM keyword, with zero for cells without a coarse group. */
    std::unique_ptr<rd::KW> alloc_corsnum_kw() const;

    bool dual_grid() const {
        return this->dualp_flag != FILEHEAD_SINGLE_POROSITY;
    }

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

    /** Loads a grid from a GRID or EGRID file (formatted or unformatted).
        Throws std::invalid_argument if the file is of any other type. */
    static rd_grid_ptr read(const std::filesystem::path &filename,
                            bool apply_mapaxes = true);

    /** Loads the grid corresponding to case_input, which is either a
        GRID/EGRID file or a case name from which such a file is found.
        Returns nullptr if no GRID/EGRID file can be found. */
    static rd_grid_ptr load_case(const std::string &case_input,
                                 bool apply_mapaxes = true);

    /** Creates a rectangular grid with dimensions nx x ny x nz and cells of
        size dx x dy x dz. actnum, if not nullptr, has length nx*ny*nz with
        actnum[i + j*nx + k*nx*ny] == 1 for active cells and 0 for inactive
        cells. If actnum is nullptr all cells are active. */
    static rd_grid_ptr make_rectangular(size_t nx, size_t ny, size_t nz,
                                        double dx, double dy, double dz,
                                        const int *actnum = nullptr);

    /** If you create/load rd::KW instances for the various fields, this
        function can be used to create a grid, without going through a
        GRID/EGRID file. Does not support LGR or coarsening hierarchies. */
    static rd_grid_ptr read_grdecl(size_t nx, size_t ny, size_t nz,
                                   const rd::KW *zcorn_kw,
                                   const rd::KW *coord_kw,
                                   const rd::KW *actnum_kw = nullptr,
                                   const rd::KW *mapaxes_kw = nullptr);

private:
    size_t
        lgr_nr; /* EGRID files: corresponds to item 4 in gridhead - 0 for the main grid.
                   GRID files: 0 for the main grid, then 1 -> number of LGRs in
                               order read from file*/
    std::string name;  /* the name of the file for the main grid
                        - name of the lgr for lgrs. */
    size_t ny, nz, nx; /* validated in the constructor */
    size_t size;       /* == nx*ny*nz */
    size_t total_active;
    size_t total_active_fracture;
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
    std::vector<Cell> cells;

    std::optional<std::string>
        parent_name; /* the name of the parent for a nested lgr
                        - for the main grid, and also a lgr descending directly
                        from the main grid this will be nullopt. */
    std::unordered_map<std::string, rd::Grid *> children;
    const rd::Grid *parent_grid; /* the parent grid for this (lgr)
                                         - NULL for the main grid. */
    const rd::Grid *global_grid; /* the global grid
                                        - NULL for the main grid. */

    bool coarsening_active;
    /** Group numbers are file supplied and may be sparse, so the groups are
        stored by number rather than in a vector indexed by number. */
    std::unordered_map<int, std::unique_ptr<rd::CoarseCell>> coarse_cells;
    /** the two fields below are for *storing* lgr grid instances. observe
        that these fields will be NULL for lgr grids, i.e. grids with
        lgr_nr > 0. */
    std::vector<rd_grid_ptr>
        LGR_list; /* a vector of rd_grid instances for LGRs. The index
                     corresponds to the order LGRs are read from file.
                     The vector is empty except for the main grid.*/
    std::vector<size_t>
        lgr_index_map; /* a vector that maps LGR-nr for EGRID files to index into the LGR_list.*/
    std::unordered_map<std::string, rd::Grid *>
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
    /** The lgr covering each host cell, indexed by global index. The vector
        may be shorter than cells; cells beyond its end are not part of an
        lgr. The grids are owned by the main grid. */
    std::vector<const rd::Grid *> cell_lgrs;
    /** The one based global index of the host cell of each lgr cell as in the
        HOSTNUM keyword, indexed by global index. Values below one, and cells
        beyond the end of the vector, have no host cell. */
    std::vector<int> hostnum;
    /** The one based coarse group number of each cell as in the CORSNUM
        keyword, indexed by global index. Values below one, and cells beyond
        the end of the vector, are not part of a coarse group. */
    std::vector<int> corsnum;
    /** The non-neighbour connections of each cell, indexed by global index.
        The vector may be shorter than cells; cells beyond its end have no
        non-neighbour connections. */
    std::vector<std::unique_ptr<rd::NNCInfo>> cell_nnc_infos;

    /** Throws std::invalid_argument unless this is the main grid. */
    void assert_main_grid() const;

    /** i, j and k must already have been validated against the grid
        dimensions. */
    size_t get_global_index__(size_t i, size_t j, size_t k) const;

    /** Throws std::out_of_range if global_index is not a cell. */
    void check_cell_index(size_t global_index) const;

    /** Marks the host cell as covered by lgr_grid, which is owned by the main
        grid. Throws std::out_of_range if global_index is not a cell. */
    void set_cell_lgr(size_t global_index, const rd::Grid *lgr_grid);

    /** Sets the host cell of an lgr cell as the one based global index of the
        host cell in the HOSTNUM keyword. Values below one mean no host cell.
        Throws std::out_of_range if global_index is not a cell. */
    void set_hostnum(size_t global_index, int value);

    /** Sets the coarse group of a cell as the one based group number in the
        CORSNUM keyword. Values below one mean no coarse group. Throws
        std::out_of_range if global_index is not a cell. */
    void set_corsnum(size_t global_index, int value);

    void taint_cells();
    void set_cell_EGRID(size_t i, size_t j, size_t k, double x[4][2],
                        double y[4][2], double z[4][2], const int *actnum);
    void set_cell_GRID(int coords_size, const int *coords,
                       const float *corners);
    void init_index_map__(std::vector<std::optional<size_t>> &index_map,
                          std::vector<size_t> &inv_index_map, int active_mask,
                          int type_index) const;
    void realloc_index_map();
    void set_active_index();
    void update_index();
    rd::CoarseCell *get_or_create_coarse_cell(int coarse_nr);
    void init_coarse_cells();
    void init_mapaxes(bool apply_mapaxes, const float *mapaxes);

    /** Adds lgr_grid to this main grid, which takes ownership. */
    rd::Grid *add_lgr(rd_grid_ptr lgr_grid);
    void install_lgr_common(rd::Grid *lgr_grid);
    /** Installs lgr_grid as an lgr of this (host) grid. */
    void install_lgr_EGRID(rd::Grid *lgr_grid, const int *hostnum);
    void install_lgr_GRID(rd::Grid *lgr_grid);
    void set_lgr_name_EGRID(const rd::File *rd_file, size_t grid_nr);
    void set_lgr_name_GRID(const rd::File *rd_file, size_t grid_nr);
    void init_GRDECL_data_jslice(const float *zcorn, const float *coord,
                                 const int *actnum, size_t j);
    void init_nnc_cells(const rd::Grid *grid2, const rd::KW *keyword1,
                        const rd::KW *keyword2);
    void init_nnc(rd::File *rd_file);
    void init_nnc_amalgamated(rd::File *rd_file);

    bool compare_coarse_cells(const rd::Grid *g2, bool verbose) const;
    bool compare_cells(rd::Grid *g2, bool include_nnc, bool verbose);
    bool compare_index(const rd::Grid *g2, bool verbose) const;
    bool compare_mapaxes(const rd::Grid *g2, bool verbose) const;
    bool compare__(rd::Grid *g2, bool include_nnc, bool verbose);

    bool cell_contains_xyz3(size_t i, size_t j, size_t k, double x, double y,
                            double z) const;
    std::optional<size_t> box_contains_xyz(std::vector<bool> &visited,
                                           size_t i1, size_t i2, size_t j1,
                                           size_t j2, size_t k1, size_t k2,
                                           const rd::Point *p) const;
    std::optional<size_t>
    get_global_index_from_xyz_around_box(std::vector<bool> &visited,
                                         size_t start_index, size_t delta,
                                         const rd::Point *p) const;
    bool sublayer_contanins_xy__(double x, double y, size_t k, size_t i1,
                                 size_t i2, size_t j1, size_t j2,
                                 rd::Polygon *polygon) const;
    double get_top1(size_t global_index) const;
    double get_bottom1(size_t global_index) const;
    std::optional<size_t> get_property_index__(const rd::KW *rd_kw, size_t i,
                                               size_t j, size_t k) const;
    bool test_lgr_consistency2(const rd::Grid *child) const;

    void fwrite_GRID__(int coords_size, ERT::FortIO &fortio,
                       UnitSystem output_unit) const;
    void fwrite_main_EGRID_header(ERT::FortIO &fortio,
                                  UnitSystem output_unit) const;
    std::optional<size_t> get_bottom_valid_index(size_t i, size_t j) const;
    std::optional<size_t> get_top_valid_index(size_t i, size_t j) const;
    bool init_coord_section__(size_t i, size_t j, size_t i_corner,
                              size_t j_corner, bool force_set,
                              float *coord_float, double *coord_double) const;
    void init_coord_section(size_t i, size_t j, float *coord_float,
                            double *coord_double) const;
    void assert_coord_kw();
    void fwrite_self_nnc(ERT::FortIO &fortio) const;
    void fwrite_EGRID__(ERT::FortIO &fortio, UnitSystem output_unit);
    std::unique_ptr<rd::KW> alloc_volume_kw_active() const;
    std::unique_ptr<rd::KW> alloc_volume_kw_global() const;

    static rd_grid_ptr
    alloc_GRDECL_kw__(rd::Grid *global_grid, int dualp_flag, bool apply_mapaxes,
                      const rd::KW *gridhead_kw, const rd::KW *zcorn_kw,
                      const rd::KW *coord_kw, const rd::KW *gridunit_kw,
                      const rd::KW *mapaxes_kw, const rd::KW *corsnum_kw,
                      const rd::KW *actnum_kw);
    static rd_grid_ptr alloc_EGRID__(rd::Grid *main_grid,
                                     const rd::File *rd_file, size_t grid_nr,
                                     bool apply_mapaxes);
    static rd_grid_ptr alloc_EGRID(const char *grid_file, bool apply_mapaxes);
    static rd_grid_ptr
    alloc_GRID_data__(rd::Grid *global_grid, size_t num_coords,
                      UnitSystem unit_system, int dualp_flag,
                      bool apply_mapaxes, size_t nx, size_t ny, size_t nz,
                      size_t grid_nr, int coords_size, const int **coords,
                      const float **corners, const float *mapaxes);
    static rd_grid_ptr alloc_GRID__(rd::Grid *global_grid,
                                    const rd::File *rd_file, size_t cell_offset,
                                    size_t grid_nr, int dualp_flag,
                                    bool apply_mapaxes);
    static rd_grid_ptr alloc_GRID(const char *grid_file, bool apply_mapaxes);
};
} // namespace rd
