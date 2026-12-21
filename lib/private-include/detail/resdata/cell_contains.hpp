#pragma once

#include <detail/resdata/rd_point.hpp>

typedef enum {
    NOT_ON_FACE,
    BELONGS_TO_CELL,
    BELONGS_TO_OTHER
} face_status_enum;

/** Returns true if and only if p is on one of the cells faces and
    "belongs" to this cell, where the cell is given by its eight corners
    and decomposed by "method". This is done such that every point is
    contained in at most one cell.

    Known caveats when using this function:
    - if a point is on the surface of a/many cells, but for all of these cells
    the point is contained on two opposite sides of the cell. Imagine a cake
    being cut as a cake should be cut. To which of the slices does the center
    point of the cake belong? This is a somewhat obscure situation and it is
    not possible to circumvent by only considering the grid cell by cell.
    - if there is a fault and this cell is on the border of the grid.
    - if a cells projection to the xy-plane is concave, this method might give
    false positives.

    Note: The correctness of this function relies *HEAVILY* on the permutation of the
    tetrahedrons in the decompositions. */
face_status_enum on_cell_face(const rd::Point (&corner_list)[8], int method,
                              const rd::Point *p, bool max_i, bool max_j,
                              bool max_k);

/** Returns true if and only if the cell given by its eight corners,
    decomposed by "method", contains the point "p". This is done by
    decomposing the cell into 5 tetrahedrons according to the decomposition
    method for the faces.

    Assumes the cell to not be self-intersecting!

    Note: This function relies *HEAVILY* on the permutation of tetrahedron_permutations. */
bool concave_cell_contains(const rd::Point (&corner_list)[8], int method,
                           const rd::Point *p);
