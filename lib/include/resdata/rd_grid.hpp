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
};
} // namespace rd

bool rd_grid_have_coarse_cells(const rd_grid_type *main_grid);
bool rd_grid_cell_in_coarse_group1(const rd_grid_type *main_grid,
                                   size_t global_index);
size_t rd_grid_get_num_coarse_groups(const rd_grid_type *main_grid);
rd_coarse_cell_type *rd_grid_iget_coarse_group(const rd_grid_type *rd_grid,
                                               int coarse_nr);
std::vector<double> rd_grid_get_column_property(const rd_grid_type *rd_grid,
                                                const rd::KW *rd_kw, size_t i,
                                                size_t j);
void rd_grid_get_cell_corner_xyz1(const rd_grid_type *grid, size_t global_index,
                                  int corner_nr, double *xpos, double *ypos,
                                  double *zpos);
void rd_grid_get_corner_xyz(const rd_grid_type *grid, size_t i, size_t j,
                            size_t k, double *xpos, double *ypos, double *zpos);

double rd_grid_get_cell_dx1(const rd_grid_type *grid, size_t global_index);
double rd_grid_get_cell_dy1(const rd_grid_type *grid, size_t global_index);
double rd_grid_get_cell_dz1(const rd_grid_type *grid, size_t global_index);
double rd_grid_get_cell_thickness1(const rd_grid_type *grid,
                                   size_t global_index);

void rd_grid_get_distance(rd_grid_type *grid, size_t global_index1,
                          size_t global_index2, double *dx, double *dy,
                          double *dz);
double rd_grid_get_cdepth1(rd_grid_type *grid, size_t global_index);
bool rd_grid_cell_contains_xyz1(const rd_grid_type *rd_grid,
                                size_t global_index, double x, double y,
                                double z);
double rd_grid_get_cell_volume1(const rd_grid_type *rd_grid,
                                size_t global_index);
double rd_grid_get_cell_volume1A(const rd_grid_type *rd_grid,
                                 size_t active_index);
std::optional<size_t> rd_grid_get_global_index_from_xyz(
    rd_grid_type *grid, double x, double y, double z,
    std::optional<size_t> start_index = std::nullopt);
bool rd_grid_get_ij_from_xy(const rd_grid_type *grid, double x, double y,
                            size_t k, size_t *i, size_t *j);
const char *rd_grid_get_name(const rd_grid_type *);
std::optional<size_t> rd_grid_get_active_index3(const rd_grid_type *rd_grid,
                                                size_t i, size_t j, size_t k);
std::optional<size_t> rd_grid_get_active_index1(const rd_grid_type *rd_grid,
                                                size_t global_index);
std::optional<size_t>
rd_grid_get_active_fracture_index1(const rd_grid_type *rd_grid,
                                   size_t global_index);
bool rd_grid_cell_active3(const rd_grid_type *, size_t, size_t, size_t);
bool rd_grid_cell_active1(const rd_grid_type *, size_t);
bool rd_grid_ijk_valid(const rd_grid_type *, size_t, size_t, size_t);
size_t rd_grid_get_global_index3(const rd_grid_type *, size_t, size_t, size_t);
size_t rd_grid_get_global_index1A(const rd_grid_type *rd_grid,
                                  size_t active_index);
std::optional<size_t> rd_grid_get_global_index1F(const rd_grid_type *rd_grid,
                                                 size_t active_fracture_index);

const nnc_info_type *rd_grid_get_cell_nnc_info1(const rd_grid_type *grid,
                                                size_t global_index);
void rd_grid_add_self_nnc(rd_grid_type *grid1, size_t g1, size_t g2,
                          size_t nnc_index);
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
std::unique_ptr<rd::KW> rd_grid_alloc_volume_kw(const rd_grid_type *grid,
                                                bool active_size);
std::optional<std::unique_ptr<rd::KW>>
rd_grid_alloc_mapaxes_kw(const rd_grid_type *grid);
std::unique_ptr<rd::KW> rd_grid_alloc_coord_kw(const rd_grid_type *grid);

void rd_grid_free(rd_grid_type *);
void rd_grid_get_dims(const rd_grid_type *, size_t *, size_t *, size_t *,
                      size_t *);
size_t rd_grid_get_nz(const rd_grid_type *grid);
size_t rd_grid_get_nx(const rd_grid_type *grid);
size_t rd_grid_get_ny(const rd_grid_type *grid);
size_t rd_grid_get_nactive(const rd_grid_type *grid);
size_t rd_grid_get_nactive_fracture(const rd_grid_type *grid);
void rd_grid_get_ijk1(const rd_grid_type *, size_t global_index, size_t *,
                      size_t *, size_t *);
void rd_grid_get_xyz3(rd_grid_type *, size_t, size_t, size_t, double *,
                      double *, double *);
void rd_grid_get_xyz1(rd_grid_type *grid, size_t global_index, double *xpos,
                      double *ypos, double *zpos);

size_t rd_grid_get_global_size(const rd_grid_type *rd_grid);
bool rd_grid_compare(rd_grid_type *g1, rd_grid_type *g2, bool include_lgr,
                     bool include_nnc, bool verbose);
size_t rd_grid_get_active_size(const rd_grid_type *rd_grid);

double rd_grid_get_top1A(const rd_grid_type *grid, size_t active_index);
double rd_grid_get_top2(const rd_grid_type *grid, size_t i, size_t j);
double rd_grid_get_bottom2(const rd_grid_type *grid, size_t i, size_t j);
std::variant<OutsideGrid, size_t> rd_grid_locate_depth(const rd_grid_type *grid,
                                                       double depth, size_t i,
                                                       size_t j);

bool rd_grid_cell_invalid1(const rd_grid_type *rd_grid, size_t global_index);

bool rd_grid_cell_valid1(const rd_grid_type *rd_grid, size_t global_index);

/** lgr related functions */
const rd_grid_type *rd_grid_get_cell_lgr1(const rd_grid_type *grid,
                                          size_t global_index);
size_t rd_grid_get_num_lgr(const rd_grid_type *main_grid);
size_t rd_grid_get_lgr_nr(const rd_grid_type *rd_grid);
rd_grid_type *rd_grid_iget_lgr(const rd_grid_type *main_grid, size_t lgr_index);
rd_grid_type *rd_grid_get_lgr_from_lgr_nr(const rd_grid_type *main_grid,
                                          size_t lgr_nr);
rd_grid_type *rd_grid_get_lgr(const rd_grid_type *main_grid,
                              const char *__lgr_name);
bool rd_grid_has_lgr(const rd_grid_type *main_grid, const char *__lgr_name);
bool rd_grid_has_lgr_nr(const rd_grid_type *main_grid, size_t lgr_nr);
const char *rd_grid_iget_lgr_name(const rd_grid_type *rd_grid,
                                  size_t lgr_index);
const char *rd_grid_get_lgr_name(const rd_grid_type *rd_grid, size_t lgr_nr);

double rd_grid_get_property(const rd_grid_type *rd_grid, const rd::KW *rd_kw,
                            size_t i, size_t j, size_t k);
bool rd_grid_test_lgr_consistency(const rd_grid_type *rd_grid);

void rd_grid_fwrite_EGRID(rd_grid_type *grid, const char *filename,
                          bool metric_output);
void rd_grid_fwrite_EGRID2(rd_grid_type *grid, const char *filename,
                           UnitSystem output_unit);

void rd_grid_fwrite_GRID2(const rd_grid_type *grid, const char *filename,
                          UnitSystem output_unit);

std::unique_ptr<rd::KW> rd_grid_alloc_zcorn_kw(const rd_grid_type *grid);
std::unique_ptr<rd::KW> rd_grid_alloc_actnum_kw(const rd_grid_type *grid);
bool rd_grid_dual_grid(const rd_grid_type *rd_grid);

bool rd_grid_cell_regular1(rd_grid_type *rd_grid, size_t global_index);
void rd_grid_init_zcorn_data(const rd_grid_type *grid, float *zcorn);
size_t rd_grid_get_zcorn_size(const rd_grid_type *grid);

void rd_grid_init_coord_data(const rd_grid_type *grid, float *coord);
size_t rd_grid_get_coord_size(const rd_grid_type *rd_grid);

void rd_grid_init_actnum_data(const rd_grid_type *grid, int *actnum);
bool rd_grid_use_mapaxes(const rd_grid_type *grid);
void rd_grid_compressed_kw_copy(const rd_grid_type *grid, rd::KW *target_kw,
                                const rd::KW *src_kw);
void rd_grid_global_kw_copy(const rd_grid_type *grid, rd::KW *target_kw,
                            const rd::KW *src_kw);
void rd_grid_export_cell_corners1(const rd_grid_type *grid, size_t global_index,
                                  double *x, double *y, double *z);

UnitSystem rd_grid_get_unit_system(const rd_grid_type *grid);
void rd_grid_export_index(const rd_grid_type *grid, int *global_index,
                          int *index_data, bool active_only);
float rd_grid_output_scaling(const rd_grid_type *grid, UnitSystem output_unit);

rd_grid_ptr make_rectangular_grid(size_t nx, size_t ny, size_t nz, double dx,
                                  double dy, double dz, const int *actnum);
rd_grid_ptr read_grid(const std::filesystem::path &filename);
