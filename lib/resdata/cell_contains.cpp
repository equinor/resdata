#include <detail/resdata/cell_contains.hpp>

#include <algorithm>
#include <cmath>

/*
  about tetraheder decomposition
  ------------------------------

  the table tetraheder_permutations describe how the cells can be
  divided into twelve tetrahedrons. the dimensions in the the table
  are as follows:

   1. the first dimension is the "way" the cell is divided into
      tetrahedrons, there are two different ways. for cells where the
      four point corners on a face are not in the same plane, the two
      methods will not give the same result. which one is "right"??

   2. the second dimension is the tetrahedron number, for each way of
      the two ways there are a total of twelve tetrahedrons.

   3. the third and list dimension is the point number in this
      tetrahedron. when forming a tetrahedron the first input point
      should always be the point corresponding to center of the
      cell. that is not explicit in this table.

   i.e. for instance the third tetrahedron for the first method
   consists of the cells:

        tetraheheder_permutations[0][2] = {0 , 4 , 5}

   in addition to the central point. the value [0..7] correspond the
   the number scheme of the corners in a cell used by eclipse:


       lower layer:   upper layer  (higher value of z - i.e. lower down in resrvoir).

         2---3           6---7
         |   |           |   |
         0---1           4---5


   table entries are ripped from resdatapost code - file: kvpvos.f in
   klib/

Method 0 corresponds to a tetrahedron decomposition which will split
the lower layer along the 1-2 diagonal and the upper layer along the
4-7 diagonal, method 1 corresponds to the alternative decomposition
which splits the lower face along the 0-3 diagnoal and the upper face
along the 5-6 diagonal.
*/

static const int tetrahedron_permutations[2][12][3] = {{// K-
                                                        {0, 1, 2},
                                                        {3, 2, 1},
                                                        // J+
                                                        {6, 2, 7},
                                                        {3, 7, 2},
                                                        // I-
                                                        {0, 2, 4},
                                                        {6, 4, 2},
                                                        // I+
                                                        {3, 1, 7},
                                                        {5, 7, 1},
                                                        // J-
                                                        {0, 4, 1},
                                                        {5, 1, 4},
                                                        // K+
                                                        {5, 4, 7},
                                                        {6, 7, 4}},
                                                       {// K-
                                                        {1, 3, 0},
                                                        {2, 0, 3},
                                                        // J+
                                                        {2, 3, 6},
                                                        {7, 6, 3},
                                                        // I-
                                                        {2, 6, 0},
                                                        {4, 0, 6},
                                                        // I+
                                                        {7, 3, 5},
                                                        {1, 5, 3},
                                                        // J-
                                                        {1, 0, 5},
                                                        {4, 5, 0},
                                                        // K+
                                                        {7, 5, 6},
                                                        {4, 6, 5}}};

typedef struct tetrahedron_struct tetrahedron_type;

struct tetrahedron_struct {
    rd::Point p0;
    rd::Point p1;
    rd::Point p2;
    rd::Point p3;
};

/** Calculates the volume of a tetrahedron, a normalization of 1/6 is
    omitted. */
static inline double tetrahedron_volume6(tetrahedron_type tet) {
    rd::Point bxc;

    // vector subtraction
    tet.p0.x -= tet.p3.x;
    tet.p0.y -= tet.p3.y;
    tet.p0.z -= tet.p3.z;

    tet.p1.x -= tet.p3.x;
    tet.p1.y -= tet.p3.y;
    tet.p1.z -= tet.p3.z;

    tet.p2.x -= tet.p3.x;
    tet.p2.y -= tet.p3.y;
    tet.p2.z -= tet.p3.z;

    // cross product
    bxc.x = tet.p1.y * tet.p2.z - tet.p1.z * tet.p2.y;
    bxc.y = -(tet.p1.x * tet.p2.z - tet.p1.z * tet.p2.x);
    bxc.z = tet.p1.x * tet.p2.y - tet.p1.y * tet.p2.x;

    // dot product
    return tet.p0.x * bxc.x + tet.p0.y * bxc.y + tet.p0.z * bxc.z;
}

/** Returns true if and only if the point p is inside the tetrahedron tet. */
static bool tetrahedron_contains(tetrahedron_type tet, const rd::Point p) {
    const double epsilon = 1e-9;
    double tetra_volume = fabs(tetrahedron_volume6(tet));

    if (tetra_volume < epsilon)
        return false;

    // Decomposes tetrahedron into 4 new tetrahedrons
    rd::Point tetra_points[4] = {tet.p0, tet.p1, tet.p2, tet.p3};
    double decomposition_volume = 0;
    for (int i = 0; i < 4; ++i) {
        const rd::Point tmp = tetra_points[i];
        tetra_points[i] = p;

        // Compute volum of decomposition tetrahedron
        tetrahedron_type dec_tet;
        dec_tet.p0 = tetra_points[0];
        dec_tet.p1 = tetra_points[1];
        dec_tet.p2 = tetra_points[2];
        dec_tet.p3 = tetra_points[3];
        decomposition_volume += fabs(tetrahedron_volume6(dec_tet));

        tetra_points[i] = tmp;
    }

    return (fabs(tetra_volume - decomposition_volume) < epsilon);
}

static double parallelogram_area3d(const rd::Point *p0, const rd::Point *p1,
                                   const rd::Point *p2) {
    rd::Point a = *p1;
    rd::Point b = *p2;
    a -= *p0;
    b -= *p0;

    const rd::Point c = a.cross(b);
    return sqrt(c.dot(c));
}

/** Returns true if and only if point p is contained in the triangle denoted by
    p0, p1 and p2. Note that if the triangle is a line, the function will still
    return true if the point lies on the line segment. */
static bool triangle_contains3d(const rd::Point *p0, const rd::Point *p1,
                                const rd::Point *p2, const rd::Point *p) {
    double epsilon = 1e-10;
    double vt = parallelogram_area3d(p0, p1, p2);

    double v1 = parallelogram_area3d(p0, p1, p);
    double v2 = parallelogram_area3d(p0, p2, p);
    double v3 = parallelogram_area3d(p1, p2, p);

    // p0, p1, p2 represents a line segment and
    // p lies on the line this segment represents
    if (vt < epsilon && fabs(v1 + v2 + v3) < epsilon) {
        double x_min = std::min({p0->x, p1->x, p2->x});
        double x_max = std::max({p0->x, p1->x, p2->x});

        double y_min = std::min({p0->y, p1->y, p2->y});
        double y_max = std::max({p0->y, p1->y, p2->y});

        double z_min = std::min({p0->z, p1->z, p2->z});
        double z_max = std::max({p0->z, p1->z, p2->z});

        return (x_min - epsilon <= p->x && p->x <= x_max + epsilon &&
                y_min - epsilon <= p->y && p->y <= y_max + epsilon &&
                z_min - epsilon <= p->z && p->z <= z_max + epsilon);
    }

    return (fabs(vt - (v1 + v2 + v3)) < epsilon);
}

/** Returns true if and only if p is on plane "plane" of cell when decomposed by "method". */
static bool on_plane(const rd::Point (&corner_list)[8], const int method,
                     const int plane, const rd::Point *p) {
    const rd::Point *p0 =
        &corner_list[tetrahedron_permutations[method][plane][0]];
    const rd::Point *p1 =
        &corner_list[tetrahedron_permutations[method][plane][1]];
    const rd::Point *p2 =
        &corner_list[tetrahedron_permutations[method][plane][2]];
    return triangle_contains3d(p0, p1, p2, p);
}

face_status_enum on_cell_face(const rd::Point (&corner_list)[8],
                              const int method, const rd::Point *p,
                              const bool max_i, const bool max_j,
                              const bool max_k) {

    int k_minus = 0, j_pluss = 1, i_minus = 2, i_pluss = 3, j_minus = 4,
        k_pluss = 5;
    bool on[6];
    for (int i = 0; i < 6; ++i) {
        on[i] = (on_plane(corner_list, method, 2 * i, p) ||
                 on_plane(corner_list, method, 2 * i + 1, p));
    }

    // Not on any of the cell sides
    if (!on[k_minus] && !on[k_pluss] && !on[j_pluss] && !on[j_minus] &&
        !on[i_minus] && !on[i_pluss])
        return NOT_ON_FACE;

    // Handles side collapses, i.e. the point is contained on opposite sides.
    // Cell passes on the responsibility if not on border of grid.
    bool i_collapse = (on[i_minus] && on[i_pluss]);
    bool j_collapse = (on[j_minus] && on[j_pluss]);
    bool k_collapse = (on[k_minus] && on[k_pluss]);

    for (int i = 0; i < 6; ++i)
        on[i] &= (!i_collapse || max_i) && (!j_collapse || max_j) &&
                 (!k_collapse || max_k);

    on[i_minus] &= !on[i_pluss];
    on[j_minus] &= !on[j_pluss];
    on[k_minus] &= !on[k_pluss];

    // Removed from all sides
    if (!on[k_minus] && !on[k_pluss] && !on[j_pluss] && !on[j_minus] &&
        !on[i_minus] && !on[i_pluss])
        return BELONGS_TO_OTHER;

    // Not on any of the lower priority sides
    if (!on[k_pluss] && !on[j_pluss] && !on[i_pluss])
        return BELONGS_TO_CELL;

    // Contained in cell due to border conditions
    // NOTE: One should read X <= Y as X "implies" Y
    if ((on[i_pluss] <= max_i) && (on[j_pluss] <= max_j) &&
        (on[k_pluss] <= max_k))
        return BELONGS_TO_CELL;

    return BELONGS_TO_OTHER;
}

/** Returns true if and only if the tetrahedron defined by p0, p1, p2, p3
    contains p.

    The sole purpose of this functions is to make concave_cell_contains
    more readable. */
static bool tetrahedron_by_points_contains(const rd::Point *p0,
                                           const rd::Point *p1,
                                           const rd::Point *p2,
                                           const rd::Point *p3,
                                           const rd::Point *p) {

    tetrahedron_type pro_tet;
    pro_tet.p0 = *p0;
    pro_tet.p1 = *p1;
    pro_tet.p2 = *p2;
    pro_tet.p3 = *p3;

    return tetrahedron_contains(pro_tet, *p);
}

bool concave_cell_contains(const rd::Point (&corner_list)[8], int method,
                           const rd::Point *p) {

    const rd::Point *dia[2][2] = {
        {&corner_list[tetrahedron_permutations[method][0][1]],
         &corner_list[tetrahedron_permutations[method][0][2]]},
        {&corner_list[tetrahedron_permutations[method][10][1]],
         &corner_list[tetrahedron_permutations[method][10][2]]}};

    const rd::Point *extra[2][2] = {
        {&corner_list[tetrahedron_permutations[method][0][0]],
         &corner_list[tetrahedron_permutations[method][1][0]]},
        {&corner_list[tetrahedron_permutations[method][10][0]],
         &corner_list[tetrahedron_permutations[method][11][0]]}};

    // Test for containment in cell core
    if (tetrahedron_by_points_contains(dia[0][0], dia[1][0], dia[0][1],
                                       dia[1][1], p))
        return true;

    // Test for containment in protrusions
    for (int i = 0; i < 2; ++i) {
        if (tetrahedron_by_points_contains(dia[i][0], dia[i][1],
                                           dia[(i + 1) % 2][0], extra[i][0], p))
            return true;

        if (tetrahedron_by_points_contains(dia[i][0], dia[(i + 1) % 2][1],
                                           dia[i][1], extra[i][1], p))
            return true;
    }

    return false;
}
