#pragma once

#include <cmath>
#include <cstdio>

namespace rd {

struct Point {
    double x;
    double y;
    double z;

    Point &operator+=(const Point &other) {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }

    Point &operator-=(const Point &other) {
        x -= other.x;
        y -= other.y;
        z -= other.z;
        return *this;
    }

    Point &operator*=(double scale_factor) {
        x *= scale_factor;
        y *= scale_factor;
        z *= scale_factor;
        return *this;
    }

    void set(double new_x, double new_y, double new_z) {
        x = new_x;
        y = new_y;
        z = new_z;
    }

    void copy_values(const Point &src) { set(src.x, src.y, src.z); }

    void mapaxes_transform(const double origo[2], const double unit_x[2],
                           const double unit_y[2]) {
        double new_x = origo[0] + x * unit_x[0] + y * unit_y[0];
        double new_y = origo[1] + x * unit_x[1] + y * unit_y[1];

        x = new_x;
        y = new_y;
    }

    void mapaxes_invtransform(const double origo[2], const double unit_x[2],
                              const double unit_y[2]) {
        double norm = 1.0 / (unit_x[0] * unit_y[1] - unit_x[1] * unit_y[0]);
        double dx = x - origo[0];
        double dy = y - origo[1];

        double org_x = (dx * unit_y[1] - dy * unit_y[0]) * norm;
        double org_y = (-dx * unit_x[1] + dy * unit_x[0]) * norm;

        x = org_x;
        y = org_y;
    }

    /** Computes the vector cross product this x other. */
    Point cross(const Point &other) const {
        return {y * other.z - z * other.y, -(x * other.z - z * other.x),
                x * other.y - y * other.x};
    }

    double dot(const Point &other) const {
        return x * other.x + y * other.y + z * other.z;
    }

    /** Whether the points are equal up to a relative tolerance. */
    bool compare(const Point &other) const {
        const double tolerance = 0.001;

        // Identical coordinates must contribute 0; otherwise a == b == -0.5
        // gives 0/0 and the NaN would make the whole comparison meaningless.
        auto relative_diff = [](double a, double b) {
            return a == b ? 0.0 : std::fabs(a - b) / std::fabs(a + b + 1);
        };

        return relative_diff(x, other.x) + relative_diff(y, other.y) +
                   relative_diff(z, other.z) <=
               tolerance;
    }

    void dump_ascii(FILE *stream, const double *offset) const {
        if (offset)
            fprintf(stream, "(%7.2f, %7.2f, %7.2f) ", x - offset[0],
                    y - offset[1], z - offset[2]);
        else
            fprintf(stream, "(%7.2f, %7.2f, %7.2f) ", x, y, z);
    }
};

} // namespace rd
