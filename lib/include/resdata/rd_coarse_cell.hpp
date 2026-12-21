#pragma once

#include <array>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <optional>
#include <vector>

namespace rd {

class CoarseCell {
    // {i1, i2 , j1 , j2 , k1 , k2}, empty until the first update
    std::optional<std::array<size_t, 6>> ijk;
    std::optional<size_t> active_index;
    std::optional<size_t> active_fracture_index;

    // Sorted lazily by get_index_vector().
    bool cell_list_sorted{false};
    std::vector<size_t> cell_list;
    std::vector<size_t> active_cells;
    std::vector<int> active_values;

    void dump(FILE *stream) const;

public:
    /** Compares the coarse cells, and prints both to stdout if they differ. */
    bool equal(const CoarseCell &other) const;

    void update(size_t i, size_t j, size_t k, size_t global_index);

    /** The bounding box of the coarse cell as {i1, i2, j1, j2, k1, k2}.
        Throws std::logic_error if update() has not been called. */
    const std::array<size_t, 6> &get_box() const;

    /** The global indices of all the cells in the coarse group, sorted
        ascending. */
    const std::vector<size_t> &get_index_vector();

    void reset_active_index();

    /** Registers the active cell global_index in the coarse cell. The first
        cell with the matrix (fracture) flag set assigns the coarse cell the
        next free active_index (active_fracture_index), which is incremented.
        active_value is a bitmask of CELL_ACTIVE_MATRIX and
        CELL_ACTIVE_FRACTURE, and must be equal for all active cells in the
        coarse cell. */
    void update_index(size_t global_index, size_t &active_index,
                      size_t &active_fracture_index, int active_value);

    /** Returns nullopt if the coarse cell has not been assigned an active
        index. */
    std::optional<size_t> get_active_index() const {
        return this->active_index;
    }

    std::optional<size_t> get_active_fracture_index() const {
        return this->active_fracture_index;
    }

    /** The global index of the index'th active cell in the coarse cell. */
    size_t iget_active_cell_index(size_t index) const {
        return this->active_cells.at(index);
    }

    /** The active bitmask (CELL_ACTIVE_MATRIX and/or CELL_ACTIVE_FRACTURE). */
    int iget_active_value(size_t index) const {
        return this->active_values.at(index);
    }

    size_t get_num_active() const { return this->active_cells.size(); }
};

} // namespace rd

using rd_coarse_cell_type = rd::CoarseCell;

inline void rd_coarse_cell_free(rd_coarse_cell_type *coarse_cell) {
    delete coarse_cell;
}

using rd_coarse_cell_ptr =
    std::unique_ptr<rd_coarse_cell_type, decltype(&rd_coarse_cell_free)>;

inline rd_coarse_cell_ptr rd_coarse_cell_alloc() {
    return {new rd::CoarseCell, &rd_coarse_cell_free};
}

inline bool rd_coarse_cell_equal(const rd_coarse_cell_type *coarse_cell1,
                                 const rd_coarse_cell_type *coarse_cell2) {
    return coarse_cell1->equal(*coarse_cell2);
}

inline void rd_coarse_cell_update(rd_coarse_cell_type *coarse_cell, size_t i,
                                  size_t j, size_t k, size_t global_index) {
    coarse_cell->update(i, j, k, global_index);
}

inline const std::array<size_t, 6> &
rd_coarse_cell_get_box(const rd_coarse_cell_type *coarse_cell) {
    return coarse_cell->get_box();
}

inline const std::vector<size_t> &
rd_coarse_cell_get_index_vector(rd_coarse_cell_type *coarse_cell) {
    return coarse_cell->get_index_vector();
}

inline void
rd_coarse_cell_reset_active_index(rd_coarse_cell_type *coarse_cell) {
    coarse_cell->reset_active_index();
}

inline void rd_coarse_cell_update_index(rd_coarse_cell_type *coarse_cell,
                                        size_t global_index,
                                        size_t *active_index,
                                        size_t *active_fracture_index,
                                        int active_value) {
    coarse_cell->update_index(global_index, *active_index,
                              *active_fracture_index, active_value);
}

inline std::optional<size_t>
rd_coarse_cell_get_active_index(const rd_coarse_cell_type *coarse_cell) {
    return coarse_cell->get_active_index();
}

inline std::optional<size_t> rd_coarse_cell_get_active_fracture_index(
    const rd_coarse_cell_type *coarse_cell) {
    return coarse_cell->get_active_fracture_index();
}

inline size_t
rd_coarse_cell_iget_active_cell_index(const rd_coarse_cell_type *coarse_cell,
                                      size_t index) {
    return coarse_cell->iget_active_cell_index(index);
}

inline int
rd_coarse_cell_iget_active_value(const rd_coarse_cell_type *coarse_cell,
                                 size_t index) {
    return coarse_cell->iget_active_value(index);
}

inline size_t
rd_coarse_cell_get_num_active(const rd_coarse_cell_type *coarse_cell) {
    return coarse_cell->get_num_active();
}
