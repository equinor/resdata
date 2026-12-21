#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <vector>
#include <stdexcept>

#include <ert/util/util.hpp>

#include <resdata/rd_kw_magic.hpp>
#include <resdata/rd_coarse_cell.hpp>

/*

  +---------+---------+---------+---------+---------+---------+
  | 24      | 25      | 26      | 27      | 28      | 29      |
  |   [X]   |   [X]   |   [X]   |   [X]   |         |         |
  |         |         |         |         |         |         |
  +---------+=========+=========+=========+=========+---------+
  | 18      | 19      . 20      . 21      . 22      | 23      |
  |   [X]   |         .         .   [C]   .         |         |          j
  |         |         .         .         .         |         |       /|\
  +---------+. . . . ... . . . ... . . . ... . . . .+---------+        |
  | 12      | 13      . 14      . 15      . 16      | 17      |        |
  |   [X]   |   [A]   .         .   [B]   .         |   [X]   |        |
  |         |         .         .         .         |         |        |
  +---------+. . . . ... . . . ... . . . ... . . . .+---------+        +---------> i
  |  6      |  7      .  8      .  9      . 10      | 11      |
  |         |         .         .         .         |         |
  |         |         .         .         .         |         |
  +---------+=========+=========+=========+=========+---------+
  |  0      |  1      |  2      |  3      |  4      |  5      |
  |         |   [X]   |   [X]   |   [X]   |         |         |
  |         |         |         |         |         |         |
  +---------+---------+---------+---------+---------+---------+


 - A global grid of nx = 6, ny = 5 cells. The running number inside
   the cells represents the cells global index.

 - The grid contains a coarse cell of dimensions 4 x 3, the coarse
   cell is in the global region: i \in [1,4] and j \in [1,3].

 - When solving the dynamical equations the properties of the coarse
   cell will enter as one entity, but when defining the grid initially
   one can in prinsiple have more than one active cell. The example
   above shows that the coarse region has three active cells, marked
   with [A], [B] and [C] respectively.

 - In the global grid the cells marked with [X] are active, i.e. when
   counting from zero the coarse cell will be the fourth active
   cell. This particular grid has a total of ten normal active cells
   (i.e. 10 x [X]) and one coarse cell which is active.


 - The dynamic variables like PRESSURE and SWAT are only represented
   with one element for the entire coarse cell. Static properties like
   PERMX and PORO are typically defined for all the cells in the
   entire grid, the different active cells in the coarse cell are
   stored in the active_cells vector, and when we just want one
   representative property from the the coarse cell the first (often
   only ...) element in this vector is used.

 ----


 - When we introduce coarse cells the mapping between global cell
   indices and active cell indices is not unique any longer. In the
   current grid active_index == 3 will point to the coarse cell, and
   all the cells in the coarse region will:

     - grid->cell_active1(global_index)      => True
     - grid->get_active_index1(global_index) => 3



For the example above the rd_coarse_cell datastructure would have the
following content:

  ijk           = {0 , 5 , 0 , 4 , k1 , k2 }
  active_index  = 3
  cell_list     = {7,8,9,10,13,14,15,16,19,20,21,22}
  active_cells  = {13,15,21}
  active_values = {1,1,1}   <= This can 2/3 for dual porosity.

*/

void rd::CoarseCell::dump(FILE *stream) const {
    fprintf(stream, "Coarse box: \n");
    if (this->ijk) {
        const auto &box = *this->ijk;
        fprintf(stream, "   i             : %3zu - %3zu\n", box[0], box[1]);
        fprintf(stream, "   j             : %3zu - %3zu\n", box[2], box[3]);
        fprintf(stream, "   k             : %3zu - %3zu\n", box[4], box[5]);
    }
    fprintf(stream, "   active_cells  : ");
    for (size_t cell : this->active_cells)
        fprintf(stream, "%5zu ", cell);
    fprintf(stream, "\n   active_values : ");
    for (int value : this->active_values)
        fprintf(stream, "%5d ", value);
    fprintf(stream, "\n");
}

bool rd::CoarseCell::equal(const CoarseCell &other) const {
    bool equal = true;
    if (this->active_index != other.active_index)
        equal = false;

    if (this->active_fracture_index != other.active_fracture_index)
        equal = false;

    if (equal)
        equal = this->ijk == other.ijk;

    if (equal)
        equal = this->active_cells == other.active_cells;

    if (equal)
        equal = this->active_values == other.active_values;

    if (equal)
        equal = this->cell_list == other.cell_list;

    if (!equal) {
        this->dump(stdout);
        other.dump(stdout);
    }

    return equal;
}

/*
  Should not be called more than once with the same arguments; that is
  not checked.
*/

void rd::CoarseCell::update(size_t i, size_t j, size_t k, size_t global_index) {
    if (this->ijk) {
        auto &box = *this->ijk;
        box[0] = std::min(box[0], i);
        box[2] = std::min(box[2], j);
        box[4] = std::min(box[4], k);

        box[1] = std::max(box[1], i);
        box[3] = std::max(box[3], j);
        box[5] = std::max(box[5], k);
    } else {
        this->ijk = std::array<size_t, 6>{i, i, j, j, k, k};
    }

    this->cell_list.push_back(global_index);
    this->cell_list_sorted = false;
}

const std::vector<size_t> &rd::CoarseCell::get_index_vector() {
    if (!this->cell_list_sorted) {
        std::sort(this->cell_list.begin(), this->cell_list.end());
        this->cell_list_sorted = true;
    }
    return this->cell_list;
}

const std::array<size_t, 6> &rd::CoarseCell::get_box() const {
    if (!this->ijk)
        throw std::logic_error("CoarseCell::get_box: the coarse cell is empty");
    return *this->ijk;
}

void rd::CoarseCell::reset_active_index() {
    this->active_index = std::nullopt;
    this->active_fracture_index = std::nullopt;
}

void rd::CoarseCell::update_index(size_t global_index, size_t *active_index,
                                  size_t *active_fracture_index,
                                  int active_value) {
    if (active_value & CELL_ACTIVE_MATRIX) {
        if (!this->active_index) {
            this->active_index = *active_index;
            (*active_index) += 1;
        }
    }

    if (active_value & CELL_ACTIVE_FRACTURE) {
        if (!this->active_fracture_index) {
            this->active_fracture_index = *active_fracture_index;
            (*active_fracture_index) += 1;
        }
    }

    this->active_cells.push_back(global_index);
    this->active_values.push_back(active_value);

    if (this->active_values.size() > 1) {
        if (this->active_values[this->active_values.size() - 2] != active_value)
            throw std::invalid_argument(
                "coarse cell must have "
                "all active cells have the same active value");
    }
}
