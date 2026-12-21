#pragma once

#include <cstddef>
#include <vector>
#include <memory>

namespace rd {

/** The non neighbour connections from one cell to the cells of one grid
    (identified by lgr_nr). */
class NNCVector {
    size_t lgr_nr;
    std::vector<size_t> grid_index_list;
    std::vector<size_t> nnc_index_list;

public:
    explicit NNCVector(size_t lgr_nr) : lgr_nr(lgr_nr) {}

    const std::vector<size_t> &get_grid_index_list() const {
        return this->grid_index_list;
    }

    const std::vector<size_t> &get_nnc_index_list() const {
        return this->nnc_index_list;
    }

    size_t iget_nnc_index(size_t index) const {
        return this->nnc_index_list.at(index);
    }

    size_t iget_grid_index(size_t index) const {
        return this->grid_index_list.at(index);
    }

    void add_nnc(size_t global_cell_number, size_t nnc_index) {
        this->grid_index_list.push_back(global_cell_number);
        this->nnc_index_list.push_back(nnc_index);
    }

    size_t get_lgr_nr() const { return this->lgr_nr; }

    size_t get_size() const { return this->grid_index_list.size(); }

    /** Compares two vectors; two null pointers are equal, and a null pointer
        is never equal to a vector. */
    static bool equal(const NNCVector *vector1, const NNCVector *vector2) {
        if (vector1 == vector2)
            return true;

        if (vector1 == nullptr || vector2 == nullptr)
            return false;

        return vector1->lgr_nr == vector2->lgr_nr &&
               vector1->grid_index_list == vector2->grid_index_list &&
               vector1->nnc_index_list == vector2->nnc_index_list;
    }
};

} // namespace rd

using nnc_vector_type = rd::NNCVector;

inline nnc_vector_type *nnc_vector_alloc(size_t lgr_nr) {
    return new rd::NNCVector(lgr_nr);
}

inline void nnc_vector_free(nnc_vector_type *nnc_vector) { delete nnc_vector; }

inline bool nnc_vector_equal(const nnc_vector_type *nnc_vector1,
                             const nnc_vector_type *nnc_vector2) {
    return rd::NNCVector::equal(nnc_vector1, nnc_vector2);
}

inline const std::vector<size_t> &
nnc_vector_get_grid_index_list(const nnc_vector_type *nnc_vector) {
    return nnc_vector->get_grid_index_list();
}

inline const std::vector<size_t> &
nnc_vector_get_nnc_index_list(const nnc_vector_type *nnc_vector) {
    return nnc_vector->get_nnc_index_list();
}

inline size_t nnc_vector_iget_nnc_index(const nnc_vector_type *nnc_vector,
                                        size_t index) {
    return nnc_vector->iget_nnc_index(index);
}

inline size_t nnc_vector_iget_grid_index(const nnc_vector_type *nnc_vector,
                                         size_t index) {
    return nnc_vector->iget_grid_index(index);
}

inline void nnc_vector_add_nnc(nnc_vector_type *nnc_vector,
                               size_t global_cell_number, size_t nnc_index) {
    nnc_vector->add_nnc(global_cell_number, nnc_index);
}

inline size_t nnc_vector_get_lgr_nr(const nnc_vector_type *nnc_vector) {
    return nnc_vector->get_lgr_nr();
}

inline size_t nnc_vector_get_size(const nnc_vector_type *nnc_vector) {
    return nnc_vector->get_size();
}

using nnc_vector_ptr =
    std::unique_ptr<nnc_vector_type, decltype(&nnc_vector_free)>;

inline nnc_vector_ptr make_nnc_vector(size_t lgr_nr) {
    return {nnc_vector_alloc(lgr_nr), &nnc_vector_free};
}
