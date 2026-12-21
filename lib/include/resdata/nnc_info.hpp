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
    std::vector<std::unique_ptr<NNCVector>>
        lgr_list; /* List of nnc_vectors for LGRs. */
    std::vector<std::optional<size_t>>
        lgr_index_map; /* Maps LGR-nr to index into lgr_list. */
    size_t lgr_nr;     /* The lgr_nr of the cell holding this NNCInfo. */

    void add_vector(std::unique_ptr<NNCVector> &&nnc_vector);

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
