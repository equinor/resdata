#pragma once
#include <cstddef>
#include <optional>
#include <vector>
#include <memory>

#include <resdata/nnc_vector.hpp>

namespace rd {

/** All the non neighbour connections of one cell, grouped by the grid (lgr)
    the connected cells are in. */
class NNCInfo {
    std::vector<nnc_vector_ptr> lgr_list; /* List of nnc_vectors for LGRs. */
    std::vector<std::optional<size_t>>
        lgr_index_map; /* Maps LGR-nr to index into lgr_list. */
    size_t lgr_nr;     /* The lgr_nr of the cell holding this NNCInfo. */

    void add_vector(nnc_vector_ptr &&nnc_vector);

public:
    explicit NNCInfo(size_t lgr_nr) : lgr_nr(lgr_nr) {}

    void add_nnc(size_t lgr_nr, size_t global_cell_number, size_t nnc_index);

    NNCVector *iget_vector(size_t lgr_index) const {
        return this->lgr_list.at(lgr_index).get();
    }

    /** Returns nullptr if there are no connections to the grid lgr_nr. */
    NNCVector *get_vector(size_t lgr_nr) const;

    NNCVector *get_self_vector() const {
        return this->get_vector(this->lgr_nr);
    }

    size_t get_lgr_nr() const { return this->lgr_nr; }

    size_t get_size() const { return this->lgr_list.size(); }

    /** Compares two infos; two null pointers are equal, and a null pointer
        is never equal to an info. */
    static bool equal(const NNCInfo *nnc_info1, const NNCInfo *nnc_info2);
};

} // namespace rd

using nnc_info_type = rd::NNCInfo;

inline nnc_info_type *nnc_info_alloc(size_t lgr_nr) {
    return new rd::NNCInfo(lgr_nr);
}

inline void nnc_info_free(nnc_info_type *nnc_info) { delete nnc_info; }

inline bool nnc_info_equal(const nnc_info_type *nnc_info1,
                           const nnc_info_type *nnc_info2) {
    return rd::NNCInfo::equal(nnc_info1, nnc_info2);
}

inline void nnc_info_add_nnc(nnc_info_type *nnc_info, size_t lgr_nr,
                             size_t global_cell_number, size_t nnc_index) {
    nnc_info->add_nnc(lgr_nr, global_cell_number, nnc_index);
}

inline nnc_vector_type *nnc_info_iget_vector(const nnc_info_type *nnc_info,
                                             size_t lgr_index) {
    return nnc_info->iget_vector(lgr_index);
}

inline nnc_vector_type *nnc_info_get_vector(const nnc_info_type *nnc_info,
                                            size_t lgr_nr) {
    return nnc_info->get_vector(lgr_nr);
}

inline nnc_vector_type *
nnc_info_get_self_vector(const nnc_info_type *nnc_info) {
    return nnc_info->get_self_vector();
}

inline size_t nnc_info_get_lgr_nr(const nnc_info_type *nnc_info) {
    return nnc_info->get_lgr_nr();
}

inline size_t nnc_info_get_size(const nnc_info_type *nnc_info) {
    return nnc_info->get_size();
}

using nnc_info_ptr = std::unique_ptr<nnc_info_type, decltype(&nnc_info_free)>;
