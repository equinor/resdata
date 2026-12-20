#include <cstddef>
#include <optional>
#include <string>
#include <tuple>
#include <algorithm>
#include <memory>

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <fmt/format.h>
#include <pybind11/numpy.h>
#include <cstdint>

#include <resdata/rd_grid.hpp>
#include <resdata/rd_util.hpp>

#include <detail/resdata/cwrap_pybind.hpp>
#include <vector>

namespace py = pybind11;
using fmt::format;

namespace {
/** Grid indices arrive from numpy as int32; reject negative values here. */
size_t checked_index(int32_t index) {
    if (index < 0)
        throw std::invalid_argument(
            format("Grid index must be non-negative, got {}", index));
    return static_cast<size_t>(index);
}

PYBIND11_MODULE(_grid, m) {
    register_exceptions(m);
    m.doc() = "pybind11 bindings between rd_grid.py and rd_grid.cpp";

    m.def(
        "_fread_alloc",
        [](std::string filename, bool apply_mapaxes) {
            return to_capsule(
                rd_grid_load_case(filename.c_str(), apply_mapaxes));
        },
        py::return_value_policy::reference);

    m.def(
        "_grdecl_create",
        [](size_t nx, size_t ny, size_t nz, py::handle zcorn, py::handle coord,
           std::optional<py::handle> actnum,
           std::optional<py::handle> mapaxes) {
            return to_capsule(rd_grid_alloc_GRDECL_kw(
                nx, ny, nz, from_cwrap<rd::KW>(zcorn),
                from_cwrap<rd::KW>(coord), from_cwrap<rd::KW>(actnum),
                from_cwrap<rd::KW>(mapaxes)));
        },
        py::return_value_policy::reference);
    m.def(
        "_alloc_rectangular",
        [](size_t nx, size_t ny, size_t nz, double dx, double dy, double dz,
           std::optional<std::vector<int>> actnum) {
            if (actnum.has_value())
                return to_capsule(rd_grid_alloc_rectangular(
                    nx, ny, nz, dx, dy, dz, actnum->data()));
            else
                return to_capsule(
                    rd_grid_alloc_rectangular(nx, ny, nz, dx, dy, dz, nullptr));
        },
        py::return_value_policy::reference);
    m.def(
        "_get_numbered_lgr",
        [](py::handle self, size_t lgr_nr) {
            return to_capsule(
                from_cwrap<rd_grid_type>(self)->get_lgr_from_lgr_nr(lgr_nr));
        },
        py::return_value_policy::reference);
    m.def(
        "_get_named_lgr",
        [](py::handle self, std::string lgr_name) {
            return to_capsule(
                from_cwrap<rd_grid_type>(self)->get_lgr(lgr_name.c_str()));
        },
        py::return_value_policy::reference);
    m.def(
        "_get_cell_lgr",
        [](py::handle self, size_t index) {
            return to_capsule(
                from_cwrap<rd_grid_type>(self)->get_cell_lgr1(index));
        },
        py::return_value_policy::reference);
    m.def("_num_coarse_groups", [](py::handle self) {
        return from_cwrap<rd_grid_type>(self)->get_num_coarse_groups();
    });
    m.def("_in_coarse_group1", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->cell_in_coarse_group1(index);
    });
    m.def("_free", [](py::handle self) {
        rd_grid_free(from_cwrap<rd_grid_type>(self));
    });
    m.def("_get_nx", [](py::handle self) {
        return from_cwrap<rd_grid_type>(self)->get_nx();
    });
    m.def("_get_ny", [](py::handle self) {
        return from_cwrap<rd_grid_type>(self)->get_ny();
    });
    m.def("_get_nz", [](py::handle self) {
        return from_cwrap<rd_grid_type>(self)->get_nz();
    });
    m.def("_get_global_size", [](py::handle self) {
        return from_cwrap<rd_grid_type>(self)->get_global_size();
    });
    m.def("_get_active", [](py::handle self) {
        return from_cwrap<rd_grid_type>(self)->get_active_size();
    });
    m.def("_get_active_fracture", [](py::handle self) {
        return from_cwrap<rd_grid_type>(self)->get_nactive_fracture();
    });
    m.def("_get_name", [](py::handle self) {
        return from_cwrap<rd_grid_type>(self)->get_name();
    });
    m.def("_ijk_valid", [](py::handle self, size_t i, size_t j, size_t k) {
        return from_cwrap<rd_grid_type>(self)->ijk_valid(i, j, k);
    });
    m.def("_get_global_index3",
          [](py::handle self, size_t i, size_t j, size_t k) {
              return from_cwrap<rd_grid_type>(self)->get_global_index3(i, j, k);
          });
    /* The Python API documents -1 for an inactive cell. */
    m.def("_get_active_index1", [](py::handle self, size_t index) {
        auto active_index =
            from_cwrap<rd_grid_type>(self)->get_active_index1(index);
        return active_index ? static_cast<int64_t>(*active_index) : -1;
    });
    /* The Python API documents -1 for a cell without an active fracture. */
    m.def("_get_active_fracture_index1", [](py::handle self, size_t index) {
        auto fracture_index =
            from_cwrap<rd_grid_type>(self)->get_active_fracture_index1(index);
        return fracture_index ? static_cast<int64_t>(*fracture_index) : -1;
    });
    m.def("_get_global_index1A", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->get_global_index1A(index);
    });
    m.def("_get_global_index1F", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->get_global_index1F(index);
    });
    m.def("_get_ijk1", [](py::handle self, size_t index) {
        size_t i = 0;
        size_t j = 0;
        size_t k = 0;
        from_cwrap<rd_grid_type>(self)->get_ijk1(index, &i, &j, &k);
        return std::make_tuple(i, j, k);
    });
    m.def("_get_xyz1", [](py::handle self, size_t index) {
        double x = 0;
        double y = 0;
        double z = 0;
        from_cwrap<rd_grid_type>(self)->get_xyz1(index, &x, &y, &z);
        return std::make_tuple(x, y, z);
    });
    m.def("_get_cell_corner_xyz1",
          [](py::handle self, size_t index, int corner_nr) {
              double x = 0;
              double y = 0;
              double z = 0;
              from_cwrap<rd_grid_type>(self)->get_cell_corner_xyz1(
                  index, corner_nr, &x, &y, &z);
              return std::make_tuple(x, y, z);
          });
    m.def("_get_corner_xyz", [](py::handle self, size_t i, size_t j, size_t k) {
        double x = 0;
        double y = 0;
        double z = 0;
        from_cwrap<rd_grid_type>(self)->get_corner_xyz(i, j, k, &x, &y, &z);
        return std::make_tuple(x, y, z);
    });
    m.def("_get_ij_xy", [](py::handle self, double x, double y, size_t k) {
        size_t i = 0;
        size_t j = 0;
        bool ok =
            from_cwrap<rd_grid_type>(self)->get_ij_from_xy(x, y, k, &i, &j);
        if (!ok)
            throw std::domain_error(fmt::format(
                "Could not find the point:({:g},{:g}) in layer:{}", x, y, k));
        return std::make_tuple(i, j);
    });
    m.def("_get_ijk_xyz", [](py::handle self, double x, double y, double z,
                             std::optional<size_t> start_index) {
        return from_cwrap<rd_grid_type>(self)->get_global_index_from_xyz(
            x, y, z, start_index);
    });
    m.def("_cell_contains",
          [](py::handle self, size_t index, double x, double y, double z) {
              return from_cwrap<rd_grid_type>(self)->cell_contains_xyz1(
                  index, x, y, z);
          });
    m.def("_cell_regular", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->cell_regular1(index);
    });
    m.def("_num_lgr", [](py::handle self) {
        return from_cwrap<rd_grid_type>(self)->get_num_lgr();
    });
    m.def("_has_numbered_lgr", [](py::handle self, size_t lgr_nr) {
        return from_cwrap<rd_grid_type>(self)->has_lgr_nr(lgr_nr);
    });
    m.def("_has_named_lgr", [](py::handle self, std::string lgr_name) {
        return from_cwrap<rd_grid_type>(self)->has_lgr(lgr_name.c_str());
    });
    m.def("_grid_value",
          [](py::handle self, py::handle kw, size_t i, size_t j, size_t k) {
              return from_cwrap<rd_grid_type>(self)->get_property(
                  from_cwrap<rd::KW>(kw), i, j, k);
          });
    m.def("_get_cell_volume", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->get_cell_volume1(index);
    });
    m.def("_get_cell_thickness", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->get_cell_thickness1(index);
    });
    m.def("_get_cell_dx", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->get_cell_dx1(index);
    });
    m.def("_get_cell_dy", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->get_cell_dy1(index);
    });
    m.def("_get_depth", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->get_cdepth1(index);
    });
    m.def("_load_column",
          [](py::handle self, py::handle kw, size_t i, size_t j) {
              return from_cwrap<rd_grid_type>(self)->get_column_property(
                  from_cwrap<rd::KW>(kw), i, j);
          });
    m.def("_get_top", [](py::handle self, size_t i, size_t j) {
        return from_cwrap<rd_grid_type>(self)->get_top2(i, j);
    });
    m.def("_get_top1A", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->get_top1A(index);
    });
    m.def("_get_bottom", [](py::handle self, size_t i, size_t j) {
        return from_cwrap<rd_grid_type>(self)->get_bottom2(i, j);
    });
    m.def("_locate_depth",
          [](py::handle self, double depth, size_t i, size_t j) -> py::object {
              auto *grid = from_cwrap<rd_grid_type>(self);
              auto result = grid->locate_depth(depth, i, j);
              if (auto *k = std::get_if<size_t>(&result))
                  return py::int_(*k);
              if (std::get<OutsideGrid>(result) == OutsideGrid::above)
                  return py::int_(-1);
              return py::int_(-1) * py::int_(grid->get_nz());
          });
    m.def("_invalid_cell", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->cell_invalid1(index);
    });
    m.def("_valid_cell", [](py::handle self, size_t index) {
        return from_cwrap<rd_grid_type>(self)->cell_valid1(index);
    });
    m.def("_get_distance", [](py::handle self, size_t index1, size_t index2) {
        double dx = 0;
        double dy = 0;
        double dz = 0;
        from_cwrap<rd_grid_type>(self)->get_distance(index1, index2, &dx, &dy,
                                                     &dz);
        return std::make_tuple(dx, dy, dz);
    });
    m.def("_fwrite_GRID2", [](py::handle self, std::string filename,
                              UnitSystem rd_unit) {
        from_cwrap<rd_grid_type>(self)->fwrite_GRID2(filename.c_str(), rd_unit);
    });
    m.def("_fwrite_EGRID2",
          [](py::handle self, std::string filename, UnitSystem rd_unit) {
              from_cwrap<rd_grid_type>(self)->fwrite_EGRID2(filename.c_str(),
                                                            rd_unit);
          });
    m.def("_equal", [](py::handle self, py::handle other, bool include_lgr,
                       bool include_nnc, bool verbose) {
        return from_cwrap<rd_grid_type>(self)->compare(
            from_cwrap<rd_grid_type>(other), include_lgr, include_nnc, verbose);
    });
    m.def("_dual_grid", [](py::handle self) {
        return from_cwrap<rd_grid_type>(self)->dual_grid();
    });
    m.def("_init_actnum", [](py::handle self) {
        auto rd_grid = from_cwrap<rd_grid_type>(self);
        py::ssize_t size = static_cast<py::ssize_t>(rd_grid->get_global_size());
        std::vector<py::ssize_t> shape = {size};
        py::array_t<int> data(shape);
        auto data_buffer = data.request();
        auto data_ptr = static_cast<int *>(data_buffer.ptr);
        std::fill(data_ptr, data_ptr + data_buffer.size, 0);

        rd_grid->init_actnum_data(data_ptr);

        return data;
    });
    m.def(
        "_init_actnum_kw",
        [](py::handle self) {
            auto rd_grid = from_cwrap<rd_grid_type>(self);
            const size_t size = rd_grid->get_global_size();
            std::unique_ptr<rd::KW> actnum =
                std::make_unique<rd::KW>("ACTNUM", size, RD_INT);
            rd_grid->init_actnum_data(actnum->get_vector<int>().data());

            return to_capsule(actnum.release());
        },
        py::return_value_policy::reference);
    m.def("_compressed_kw_copy",
          [](py::handle self, py::handle kw_copy, py::handle kw) {
              from_cwrap<rd_grid_type>(self)->compressed_kw_copy(
                  from_cwrap<rd::KW>(kw_copy), from_cwrap<rd::KW>(kw));
          });
    m.def("_global_kw_copy",
          [](py::handle self, py::handle kw_copy, py::handle kw) {
              from_cwrap<rd_grid_type>(self)->global_kw_copy(
                  from_cwrap<rd::KW>(kw_copy), from_cwrap<rd::KW>(kw));
          });
    m.def(
        "_create_volume_keyword",
        [](py::handle self, bool active_size) {
            return to_capsule(from_cwrap<rd_grid_type>(self)
                                  ->alloc_volume_kw(active_size)
                                  .release());
        },
        py::return_value_policy::reference);
    m.def("_use_mapaxes", [](py::handle self) {
        return from_cwrap<rd_grid_type>(self)->use_mapaxes();
    });
    m.def(
        "_export_coord",
        [](py::handle self) {
            return to_capsule(
                from_cwrap<rd_grid_type>(self)->alloc_coord_kw().release());
        },
        py::return_value_policy::reference);
    m.def(
        "_export_zcorn",
        [](py::handle self) {
            return to_capsule(
                from_cwrap<rd_grid_type>(self)->alloc_zcorn_kw().release());
        },
        py::return_value_policy::reference);
    m.def(
        "_export_actnum",
        [](py::handle self) {
            return to_capsule(
                from_cwrap<rd_grid_type>(self)->alloc_actnum_kw().release());
        },
        py::return_value_policy::reference);
    m.def(
        "_export_mapaxes",
        [](py::handle self) -> py::object {
            if (auto mapaxes =
                    from_cwrap<rd_grid_type>(self)->alloc_mapaxes_kw())
                return to_capsule(mapaxes->release());
            else
                return py::none();
        },
        py::return_value_policy::reference);
    m.def("_get_unit_system", [](py::handle self) {
        return static_cast<int>(
            from_cwrap<rd_grid_type>(self)->get_unit_system());
    });
    m.def("_export_index_frame", [](py::handle self, bool active_only) {
        auto rd_grid = from_cwrap<rd_grid_type>(self);
        ptrdiff_t size =
            static_cast<ptrdiff_t>(active_only ? rd_grid->get_active_size()
                                               : rd_grid->get_global_size());

        py::array_t<int> indx(size);
        py::array_t<int> data(std::vector<ptrdiff_t>{size, 4});
        rd_grid->export_index(indx.mutable_data(), data.mutable_data(),
                              active_only);
        return std::make_tuple(indx, data);
    });
    m.def("_export_data_as_int",
          [](py::array_t<int32_t> idx, py::handle kw, int32_t fill_value) {
              auto rd_kw = from_cwrap<rd::KW>(kw);
              auto idx_buffer = idx.request();
              int32_t *idx_ptr = static_cast<int32_t *>(idx_buffer.ptr);

              py::array_t<int32_t> data(idx_buffer.size);
              auto data_buffer = data.request();
              int32_t *data_ptr = static_cast<int32_t *>(data_buffer.ptr);
              std::fill(data_ptr, data_ptr + data_buffer.size, fill_value);

              const auto &input = rd_kw->get_vector<int>();
              for (py::ssize_t i = 0; i < idx_buffer.size; i++) {
                  int32_t di = idx_ptr[i];
                  if (di >= 0)
                      data_ptr[i] = input[static_cast<size_t>(di)];
              }
              return data;
          });
    m.def("_export_data_as_double",
          [](py::array_t<int32_t> idx, py::handle kw, double fill_value) {
              auto rd_kw = from_cwrap<rd::KW>(kw);
              auto idx_buffer = idx.request();
              int32_t *idx_ptr = static_cast<int32_t *>(idx_buffer.ptr);

              py::array_t<double> data(idx_buffer.size);
              auto data_buffer = data.request();
              double *data_ptr = static_cast<double *>(data_buffer.ptr);
              std::fill(data_ptr, data_ptr + data_buffer.size, fill_value);

              for (py::ssize_t i = 0; i < idx_buffer.size; i++) {
                  int32_t di = idx_ptr[i];
                  if (di >= 0)
                      data_ptr[i] = rd_kw->as_double(static_cast<size_t>(di));
              }
              return data;
          });
    m.def("_export_volume", [](py::handle self, py::array_t<int32_t> index) {
        auto rd_grid = from_cwrap<rd_grid_type>(self);

        auto idx_buffer = index.request();
        int32_t *index_ptr = static_cast<int32_t *>(idx_buffer.ptr);

        py::array_t<double> data(idx_buffer.size);
        auto data_ptr = data.mutable_data();

        for (py::ssize_t i = 0; i < idx_buffer.size; i++) {
            data_ptr[i] =
                rd_grid->get_cell_volume1(checked_index(index_ptr[i]));
        }
        return data;
    });
    m.def("_export_position", [](py::handle self, py::array_t<int32_t> index) {
        auto rd_grid = from_cwrap<rd_grid_type>(self);

        auto idx_buffer = index.request();
        int32_t *index_ptr = static_cast<int32_t *>(idx_buffer.ptr);

        std::vector<ptrdiff_t> shape = {index.size(), 3};
        py::array_t<double> data(shape);
        auto data_ptr = data.mutable_data();

        for (py::ssize_t i = 0; i < idx_buffer.size; i++) {
            size_t g = checked_index(index_ptr[i]);
            size_t j = 3 * static_cast<size_t>(i);
            rd_grid->get_xyz1(g, &data_ptr[j], &data_ptr[j + 1],
                              &data_ptr[j + 2]);
        }
        return data;
    });
    m.def("_export_corners", [](py::handle self, py::array_t<int32_t> index) {
        auto rd_grid = from_cwrap<rd_grid_type>(self);

        std::vector<ptrdiff_t> shape = {index.size(), 24};
        py::array_t<double> data(shape);
        auto data_buffer = data.request();
        double *data_ptr = static_cast<double *>(data_buffer.ptr);

        auto idx_buffer = index.request();
        int32_t *index_ptr = static_cast<int32_t *>(idx_buffer.ptr);

        std::fill(data_ptr, data_ptr + data_buffer.size, 0.0);
        double x[8], y[8], z[8];
        size_t pos = 0;

        for (py::ssize_t i = 0; i < idx_buffer.size; i++) {
            rd_grid->export_cell_corners1(checked_index(index_ptr[i]), x, y, z);
            for (int j = 0; j < 8; j++) {
                data_ptr[pos++] = x[j];
                data_ptr[pos++] = y[j];
                data_ptr[pos++] = z[j];
            }
        }
        return data;
    });
}
} // namespace
