#pragma once

#include <array>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <vector>

namespace rd {

class CoarseCell {
    // {i1, i2 , j1 , j2 , k1 , k2}, empty until the first update
    std::optional<std::array<size_t, 6>> ijk;
    std::optional<size_t> active_index;
    std::optional<size_t> active_fracture_index;

    // Sorted ascending, as update() requires increasing global indices.
    std::vector<size_t> cell_list;
    std::vector<size_t> active_cells;
    std::vector<int> active_values;

    void dump(FILE *stream) const;

public:
    /** Compares the coarse cells, and prints both to stdout if they differ. */
    bool equal(const CoarseCell &other) const;

    /** Adds the cell (i, j, k) with global_index to the coarse cell. The
        global indices must be strictly increasing between calls, otherwise
        std::invalid_argument is thrown. */
    void update(size_t i, size_t j, size_t k, size_t global_index);

    /** The bounding box of the coarse cell as {i1, i2, j1, j2, k1, k2}.
        Throws std::logic_error if update() has not been called. */
    const std::array<size_t, 6> &get_box() const;

    /** The global indices of all the cells in the coarse group, sorted
        ascending. */
    const std::vector<size_t> &get_index_vector() const {
        return this->cell_list;
    }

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
